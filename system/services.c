/**
 * @file services.c
 * Registro minimo de tareas y servicios del arranque.
 *
 * No conoce TinyVM ni nombres concretos: main.c registra nombre, funcion,
 * pila, tipo y core; despues pide el arranque por nombre.  Las tareas se
 * crean con create_on() y los servicios son funciones que arrancan su
 * propio daemon y vuelven.
 */
#include <kernel.h>
#include <stdio.h>
#include <string.h>
#include <thread.h>
#include <semaphore.h>
#include <services.h>

enum { SVC_STOPPED = 0, SVC_STARTING, SVC_RUNNING, SVC_FAILED };

struct svc
{
    char nombre[SVC_NOMBRE];
    char ruta[SVC_RUTA];        /* solo SVC_TAREA_BC: .bc a ejecutar */
    int (*fn)(void);
    uint stack;
    uint8 core;
    uint8 tipo;
    tid_typ tid;
    uint8 estado;
};

static struct svc svctab[SVC_MAX];
static int svc_n;
static semaphore svc_sem;
static bool svc_listo;

void svc_init(void)
{
    irqmask im = disable();
    if (!svc_listo)
    {
        svc_sem = semcreate(1);
        svc_listo = TRUE;
    }
    restore(im);
}

static int svc_find(const char *nombre)
{
    int i;
    for (i = 0; i < svc_n; i++)
        if (0 == strcmp(svctab[i].nombre, nombre))
            return i;
    return -1;
}

int svc_register(const char *nombre, int (*fn)(void), uint stack,
                 int tipo, uint8 core)
{
    struct svc *e;

    svc_init();
    wait(svc_sem);
    if (svc_n >= SVC_MAX || nombre == NULL || fn == NULL)
    {
        signal(svc_sem);
        return SYSERR;
    }
    e = &svctab[svc_n++];
    strncpy(e->nombre, nombre, sizeof(e->nombre) - 1);
    e->nombre[sizeof(e->nombre) - 1] = 0;
    e->fn = fn;
    e->stack = stack;
    e->core = core;
    e->tipo = (uint8)tipo;
    e->tid = 0;
    e->ruta[0] = '\0';
    e->estado = SVC_STOPPED;
    signal(svc_sem);
    return OK;
}

/* Una app TinyVM es una tarea mas del registro, con la ruta del .bc guardada
 * en la entrada.  El runner (vmAppTask) recibe esa ruta como argumento. */
int svc_register_bc(const char *nombre, int (*fn)(void), const char *ruta,
                    uint stack, uint8 core)
{
    struct svc *e;

    svc_init();
    wait(svc_sem);
    if (svc_n >= SVC_MAX || nombre == NULL || fn == NULL || ruta == NULL)
    {
        signal(svc_sem);
        return SYSERR;
    }
    e = &svctab[svc_n++];
    strncpy(e->nombre, nombre, sizeof(e->nombre) - 1);
    e->nombre[sizeof(e->nombre) - 1] = 0;
    strncpy(e->ruta, ruta, sizeof(e->ruta) - 1);
    e->ruta[sizeof(e->ruta) - 1] = 0;
    e->fn = fn;
    e->stack = stack;
    e->core = core;
    e->tipo = SVC_TAREA_BC;
    e->tid = 0;
    e->estado = SVC_STOPPED;
    signal(svc_sem);
    return OK;
}

static int svc_alive(struct svc *e)
{
    if (e->tipo == SVC_SERVICIO)
        return e->estado == SVC_RUNNING;
    return e->tid != 0 && e->tid < NTHREAD &&
           thrtab[e->tid].state != THRFREE;
}

int svc_start(const char *nombre)
{
    struct svc snap;
    char *ruta = NULL;          /* puntero a la entrada estatica, no a snap */
    int i, rc = SYSERR;
    tid_typ tid = 0;

    svc_init();
    wait(svc_sem);
    i = svc_find(nombre);
    if (i < 0)
    {
        signal(svc_sem);
        return SYSERR;
    }
    /* Las tareas no se duplican; los servicios se reintentan siempre para
     * poder arrancarlos cuando la red ya tiene IP (o tras una caida). */
    if (svctab[i].tipo != SVC_SERVICIO &&
        svctab[i].estado == SVC_RUNNING && svc_alive(&svctab[i]))
    {
        signal(svc_sem);
        return OK;
    }
    snap = svctab[i];
    /* La app recibe la ruta como argumento y la usa mucho despues de que
     * svc_start() vuelva: debe apuntar a svctab, no a la copia local snap. */
    if (snap.tipo == SVC_TAREA_BC)
        ruta = svctab[i].ruta;
    svctab[i].estado = SVC_STARTING;
    signal(svc_sem);

    if (snap.tipo == SVC_SERVICIO)
    {
        rc = snap.fn();
    }
    else
    {
        if (snap.tipo == SVC_TAREA_BC)
            tid = create_on(snap.core, (void *)snap.fn, snap.stack, INITPRIO,
                            snap.nombre, 1, ruta);
        else
            tid = create_on(snap.core, (void *)snap.fn, snap.stack, INITPRIO,
                            snap.nombre, 1, NULL);
        if (tid != SYSERR)
        {
            ready(tid, RESCHED_YES);
            rc = OK;
            if (snap.tipo == SVC_TAREA_BLOQ)
            {
                while (receive() != (message)tid)
                    ;
            }
        }
    }

    wait(svc_sem);
    svctab[i].tid = (rc == OK && snap.tipo != SVC_SERVICIO) ? tid : 0;
    svctab[i].estado = (rc == OK) ? SVC_RUNNING : SVC_FAILED;
    signal(svc_sem);
    return rc;
}

int svc_wait(const char *nombre)
{
    struct svc snap;
    int i;

    svc_init();
    wait(svc_sem);
    i = svc_find(nombre);
    if (i < 0 || svctab[i].tipo == SVC_SERVICIO || svctab[i].tid == 0)
    {
        signal(svc_sem);
        return SYSERR;
    }
    snap = svctab[i];
    signal(svc_sem);

    while (receive() != (message)snap.tid)
        ;

    wait(svc_sem);
    svctab[i].estado = SVC_STOPPED;
    svctab[i].tid = 0;
    signal(svc_sem);
    return OK;
}

int svc_stop(const char *nombre)
{
    struct svc snap;
    int i;

    svc_init();
    wait(svc_sem);
    i = svc_find(nombre);
    if (i < 0 || svctab[i].tipo == SVC_SERVICIO)
    {
        signal(svc_sem);
        return SYSERR;
    }
    snap = svctab[i];
    signal(svc_sem);

    if (svc_alive(&snap))
        kill((int)snap.tid);

    wait(svc_sem);
    svctab[i].estado = SVC_STOPPED;
    svctab[i].tid = 0;
    signal(svc_sem);
    return OK;
}

int svc_status(const char *nombre)
{
    int i, vivo;

    svc_init();
    wait(svc_sem);
    i = svc_find(nombre);
    if (i < 0)
    {
        signal(svc_sem);
        return SYSERR;
    }
    vivo = svc_alive(&svctab[i]);
    if (!vivo && svctab[i].estado == SVC_RUNNING)
        svctab[i].estado = SVC_STOPPED;
    signal(svc_sem);
    return vivo ? 1 : 0;
}

void svc_list(void)
{
    static const char *est[] = { "parado", "arrancando", "activo", "fallido" };
    static const char *tip[] = { "tarea", "tarea-bloq", "servicio",
                                 "tarea-bc" };
    int i;

    svc_init();
    wait(svc_sem);
    printf("Registro de arranque:\n");
    for (i = 0; i < svc_n; i++)
    {
        if (svctab[i].estado == SVC_RUNNING && !svc_alive(&svctab[i]))
            svctab[i].estado = SVC_STOPPED;
        printf("  %-10s %-11s %-10s tid=%d", svctab[i].nombre,
               tip[svctab[i].tipo], est[svctab[i].estado],
               (int)svctab[i].tid);
        if (svctab[i].tipo == SVC_TAREA_BC)
            printf(" bc=%s", svctab[i].ruta);
        printf("\n");
    }
    signal(svc_sem);
}
