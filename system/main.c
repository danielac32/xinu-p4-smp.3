/**
 * @file     main.c
 */
/* Embedded Xinu, Copyright (C) 2009, 2013.  All rights reserved. */

#include <device.h>
#include <net.h>
#include <network.h>
#include <platform.h>
#include <shell.h>
#include <stdio.h>
#include <thread.h>
#include <version.h>
#include <string.h>
#include <stdlib.h>
#include <services.h>
#include <wifinet.h>
#include <seguridad.h>
#include "../ui/ui_dashboard.h"     /* ui_dashboard_task: UI en tarea propia */
static void print_os_info(void);
extern int bootTask(void);
extern int netBootTask(void);
extern int p4demoTask(void);

/* Envoltorios con firma int(void) para el registro: las tareas devuelven su
 * valor normal y los servicios arrancan su daemon y vuelven. */

/* TRUE si ya hay una hebra viva con ese prefijo.  Evita duplicar servidores
 * cuando se reintenta el arranque al recuperar la red. */
static int thread_prefix_alive(const char *pref, int n)
{
    int i;
    irqmask im = disable();

    for (i = 0; i < NTHREAD; i++)
    {
        if (thrtab[i].state != THRFREE &&
            0 == strncmp(thrtab[i].name, pref, n))
        {
            restore(im);
            return TRUE;
        }
    }
    restore(im);
    return FALSE;
}

/* Los servidores TCP necesitan ETH0 con IP.  El script arranca netready
 * despues de wifiwatch y antes de los servidores; netready duerme hasta que
 * la red esta lista, sin busy-wait. */
static bool net_ready(void)
{
    struct netif *nif = netLookup(getdev("ETH0"));
    char ip[24];

    if (nif == NULL || nif->state != NET_ALLOC)
        return FALSE;
    netaddrsprintf(ip, &nif->ip);
    return strcmp(ip, "0.0.0.0") != 0 && strcmp(ip, "NULL") != 0 &&
           strcmp(ip, "ERROR") != 0;
}

static int netReadyTask(void)
{
    while (!net_ready())
        sleep(1000);
    return OK;
}

static int shell_start(void)
{
    return shell(CONSOLE, CONSOLE, CONSOLE);
}

static int ssh_start(void)
{
    char *a[] = { (char *)"sshd", NULL };
    if (thread_prefix_alive("sshServ_", 8)) return OK;
    if (!net_ready()) return SYSERR;
    return xsh_sshd(1, a) == SHELL_OK ? OK : SYSERR;
}

static int telnet_start(void)
{
    char *a[] = { (char *)"telnetserver", NULL };
    if (thread_prefix_alive("telnetServ", 10)) return OK;
    if (!net_ready()) return SYSERR;
    return xsh_telnetserver(1, a) == SHELL_OK ? OK : SYSERR;
}

static int http_start(void)
{
    char *a[] = { (char *)"httpd", NULL };
    if (thread_prefix_alive("httpd", 5)) return OK;
    if (!net_ready()) return SYSERR;
    return xsh_httpd(1, a) == SHELL_OK ? OK : SYSERR;
}

static int udp_start(void)
{
    char *a[] = { (char *)"udpserver", NULL };
    if (thread_prefix_alive("UDPSERVER", 9)) return OK;
    if (!net_ready()) return SYSERR;
    return xsh_udpserver(1, a) == SHELL_OK ? OK : SYSERR;
}

static int security_start(void)
{
    static int dev, port;
    tid_typ tid;

    if (thread_prefix_alive("seguridad", 9)) return OK;
    dev = getdev("ETH0");
    port = SEG_UDP_PORT;
    tid = create_on(1, (void *)seguridadUdpServer, 12288,
                    INITPRIO, "seguridad", 2, dev, port);
    if (SYSERR == (int)tid)
        return SYSERR;
    /* create_on() deja la hebra en THRSUSP: sin ready() el servidor nunca
     * corre y ps lo muestra como "susp" con pico de pila 0. */
    if (SYSERR == ready(tid, RESCHED_YES))
    {
        kill((int)tid);
        return SYSERR;
    }
    return OK;
}

thread main(void)
{
    boot_quiet = 1;                 /* silenciar INFO durante el splash */
    if (SYSERR == open(CONSOLE, SERIAL0))
    {
        kprintf("WARNING: Can't open CONSOLE over SERIAL0\r\n");
        return 0;
    }

    print_os_info();

    /* Registro explicito de tareas y servicios.  services.c solo guarda la
     * tabla; main.c decide quien existe.  El script de TinyVM solo pide por
     * nombre el orden de arranque: no conoce funciones, pilas ni cores. */
    svc_init();
    svc_register("boot",      bootTask,          16 * 1024, SVC_TAREA_BLOQ, 1);
    svc_register("netboot",   netBootTask,       16 * 1024, SVC_TAREA,      1);
    svc_register("ui-dash",   ui_dashboard_task, 64 * 1024, SVC_TAREA,      1);
    svc_register("wifiwatch", wifiWatchTask,      8 * 1024, SVC_TAREA,      1);
    svc_register("netready",  netReadyTask,       8 * 1024, SVC_TAREA_BLOQ, 1);
    svc_register("shell",     shell_start,     INITSTK,  SVC_TAREA,      0);
    svc_register("bootscript", bootScriptTask, 16 * 1024, SVC_TAREA,     1);
    svc_register("p4demoTask", p4demoTask, 16 * 1024, SVC_TAREA,     0);
    /* Apps TinyVM: el registro guarda la ruta del .bc y usa el runner comun.
     * Anadir una app es una linea aqui; el script solo hara start(nombre). */
    svc_register_bc("hello-app", (int (*)(void))vmAppTask,
                    "/apps/hello.bc", 16 * 1024, 1);
    svc_register_bc("count-app", (int (*)(void))vmAppTask,
                    "/apps/contador.bc", 16 * 1024, 1);
    svc_register("sshd",      ssh_start,       0,        SVC_SERVICIO,   1);
    svc_register("telnetd",   telnet_start,    0,        SVC_SERVICIO,   1);
    svc_register("httpd",     http_start,      0,        SVC_SERVICIO,   1);
    svc_register("udpserver", udp_start,       0,        SVC_SERVICIO,   1);
    svc_register("seguridad", security_start, 0,        SVC_SERVICIO,   1);

    /* Arranque por script: bootscript tambien es una entrada del registro.
     * main.c solo la lanza por nombre; el script decide el resto. */

#if 1
    if (SYSERR == svc_start("bootscript"))
    {
        kprintf("WARNING: no se pudo crear bootscript; consola de respaldo\r\n");
        boot_quiet = 0;
        (void)svc_start("shell");
        return 0;
    }

#else
    /* Arranque directo anterior.  Se conserva como referencia/rollback hasta
     * validar el script en placa; no se compila mientras #if 0 sea falso. */

    /* boot es bloqueante: el splash debe terminar antes de la UI.  Despues
     * arrancan red, dashboard y shell; ninguno bloquea a los demas. */
    //svc_start("boot");
    boot_quiet = 0;

    svc_start("netboot");
    svc_start("ui-dash");
    svc_start("shell");
    //svc_start("p4demoTask");
    /* La shell y el dashboard ya estan vivos: main puede esperar a netboot sin
     * dejar la pantalla negra.  wifiwatch arranca despues para no competir con
     * netboot haciendo una segunda asociacion/DHCP al mismo tiempo. */
    (void)svc_wait("netboot");
    svc_start("wifiwatch");

    /* Unico sitio donde se arrancan los servicios.  wifiwatch ya esta vivo:
     * si netboot fallo, el puede recuperar la red.  main espera aqui, pero
     * shell y dashboard siguen corriendo; no es un busy-wait. */
    while (!net_ready())
        sleep(1000);

    svc_start("sshd");
    svc_start("telnetd");
    svc_start("httpd");
    svc_start("udpserver");
    svc_start("seguridad");
#endif

    return 0;
}

#ifdef DETAIL
extern ulong cpuid;
#endif

#if __LP64__
#define HEXWIDTH 16
#define DECWIDTH 20
#else
#define HEXWIDTH 8
#define DECWIDTH 10
#endif

/* Start of kernel in memory (provided by linker)  */
extern void _start(void);

static void print_os_info(void)
{
    kprintf(VERSION);
    kprintf("\r\n\r\n");

#ifdef DETAIL
    /* Output detected platform. */
    kprintf("Processor identification: 0x%lX\r\n", cpuid);
    kprintf("Detected platform as: %s, %s\r\n\r\n",
            platform.family, platform.name);
#endif

    /* Output Xinu memory layout */
    kprintf("%*ld bytes physical memory.\r\n",
        DECWIDTH, (uintptr_t)platform.maxaddr - (uintptr_t)platform.minaddr);
#ifdef DETAIL
    kprintf("           [0x%0*X to 0x%0*X]\r\n",
        HEXWIDTH, (uintptr_t)platform.minaddr,
        HEXWIDTH, (uintptr_t)(platform.maxaddr - 1));
#endif

 

    kprintf("%*ld bytes Xinu code.\r\n", DECWIDTH, (uintptr_t)&_etext - (uintptr_t)_start);
#ifdef DETAIL
    kprintf("           [0x%0*lX to 0x%0*lX]\r\n",
        HEXWIDTH, (uintptr_t)_start,
        HEXWIDTH, (uintptr_t)&_end - 1);
#endif

    kprintf("%*ld bytes stack space.\r\n",
        DECWIDTH, (uintptr_t)memheap - (uintptr_t)&_end);
#ifdef DETAIL
    kprintf("           [0x%0*lX to 0x%0*lX]\r\n",
        HEXWIDTH, (uintptr_t)&_end,
        HEXWIDTH, (uintptr_t)memheap - 1);
#endif

    kprintf("%*ld bytes heap space.\r\n",
            DECWIDTH, (uintptr_t)platform.maxaddr - (uintptr_t)memheap);
#ifdef DETAIL
    kprintf("           [0x%0*lX to 0x%0*lX]\r\n\r\n",
        HEXWIDTH, (uintptr_t)memheap,
        HEXWIDTH, (uintptr_t)platform.maxaddr - 1);
#endif
    kprintf("\r\n");
}
