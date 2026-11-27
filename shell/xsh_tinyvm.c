/* xsh_tinyvm.c - Comando 'tinyvm': ejecuta bytecode TinyVM */
/* Embedded Xinu, Copyright (C) 2026.  All rights reserved. */

#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <shell.h>
#include <kernel.h>
#include <fsutil.h>
#include <device.h>
#include <network.h>
#include <wifinet.h>

#define TINYVM_MAXARGS 32

extern int main_vm(int argc, char **argv);

static void tinyvm_usage(void)
{
    printf("Uso: tinyvm <archivo.bc> [arg1 arg2 ...]\n");
    printf("  Ejecuta el bytecode con la VM.  Los argumentos tras el .bc\n");
    printf("  se pasan al script como strings (hostcall(\"argc\"/\"arg\")).\n");
    printf("  tinyvm version        Muestra version\n");
    printf("  tinyvm -v             Igual que 'version'\n");
}

/**
 * @ingroup shell
 *
 * Shell command (tinyvm): ejecuta un fichero .bc con la VM TinyVM.
 * Resuelve rutas relativas contra el CWD del shell (fs_cwd).
 *
 * @param nargs number of arguments in args array (incluye args[0])
 * @param args  array of arguments
 * @return OK on success, SYSERR on error
 */
shellcmd xsh_tinyvm(int nargs, char *args[])
{
    char *cargv[TINYVM_MAXARGS];
    char  bcpath[FS_PATH_MAX];
    int   i;
    int   cargc;
    int   rc;

    /* --- help / sin argumentos ---------------------------------------- */
    if (nargs == 2 &&
        (strcmp(args[1], "--help") == 0 || strcmp(args[1], "-h") == 0))
    {
        tinyvm_usage();
        return OK;
    }

    if (nargs < 2)
    {
        tinyvm_usage();
        return OK;
    }

    /* --- version: delegamos en main_vm, que ya la imprime -------------- */
    if (strcmp(args[1], "version") == 0 || strcmp(args[1], "-v") == 0)
    {
        cargv[0] = "tinyvm";
        cargv[1] = "version";
        cargv[2] = NULL;
        main_vm(2, cargv);
        return OK;
    }

    /* --- validar entorno --------------------------------------------- */
    if (!fs_mounted())
    {
        fprintf(stderr, "tinyvm: no FAT volume mounted\n");
        return SYSERR;
    }

    /* --- resolver la ruta del .bc contra fs_cwd ----------------------- */
    if (!fs_resolve(args[1], bcpath, sizeof(bcpath)))
    {
        fprintf(stderr, "tinyvm: %s: path too long\n", args[1]);
        return SYSERR;
    }

    if (!fs_exists(bcpath))
    {
        fprintf(stderr, "tinyvm: %s: no such file\n", bcpath);
        return SYSERR;
    }

    /* --- construir argv para main_vm ----------------------------------
     * argv[0] = "tinyvm"
     * argv[1] = bcpath              (resuelto contra fs_cwd)
     * argv[2..] = args[2..nargs-1]  (argumentos del script, tal cual)
     * argv[nargs] = NULL
     *
     * main_vm hace vm_run_args(bc, ..., argc - 2, &argv[2]), así que
     * respetamos ese esquema: el primer arg del script es argv[2]. */
    if (nargs > TINYVM_MAXARGS)
    {
        fprintf(stderr, "tinyvm: demasiados argumentos\n");
        return SYSERR;
    }

    cargv[0] = "tinyvm";
    cargv[1] = bcpath;
    for (i = 2; i < nargs; i++)
    {
        cargv[i] = args[i];
    }
    cargv[nargs] = NULL;
    cargc = nargs;

    rc = main_vm(cargc, cargv);
    return (rc == 0) ? OK : SYSERR;
}
/**
 * Tarea de arranque ANTIGUA: ejecutaba solo /services.bc despues de la red.
 * Se conserva como referencia, pero YA NO SE CREA en main.c: su trabajo lo
 * hace bootScriptTask con /boot.bc (que ademas arranca shell/netboot/UI).
 */
thread servicesTask(void)
{
    char *argv[] = { (char *)"tinyvm", (char *)"/services.bc", NULL };
    char ipbuf[24];
    struct netif *nif;
    int i;
    int rc;

    /* Esperar a que la red este arriba: los servidores necesitan una IP. */
    for (i = 0; i < 150; i++)
    {
        nif = netLookup(getdev("ETH0"));
        if (nif != NULL)
        {
            netaddrsprintf(ipbuf, &nif->ip);
            if (0 != strcmp(ipbuf, "0.0.0.0") &&
                0 != strcmp(ipbuf, "NULL"))
                break;
        }
        sleep(1000);
    }

    /* Esperar a la FAT y a que el script este en la microSD. */
    for (i = 0; i < 15; i++)
    {
        if (fs_mounted() && fs_exists("/services.bc"))
            break;
        sleep(2000);
    }

    if (!fs_mounted() || !fs_exists("/services.bc"))
    {
        fprintf(CONSOLE, "[services] /services.bc no encontrado; "
                         "arrancando solo sshd como respaldo\r\n");
        {
            char *sa[] = { (char *)"sshd", NULL };
            (void)xsh_sshd(1, sa);
        }
        return SYSERR;
    }

    fprintf(CONSOLE, "[services] ejecutando /services.bc\r\n");
    rc = main_vm(2, argv);
    fprintf(CONSOLE, "[services] script terminado\r\n");
    return OK;
}

/**
 * Runner generico de apps TinyVM registradas en system/main.c.  El registro
 * guarda la ruta del .bc y se la pasa como primer argumento a esta hebra, asi
 * que no hace falta un wrapper en C por cada app.
 */
int vmAppTask(char *ruta)
{
    char *argv[] = { (char *)"tinyvm", ruta, NULL };
    int rc;

    if (ruta == NULL || ruta[0] == '\0')
        return SYSERR;
    fprintf(CONSOLE, "[vmapp] ejecutando %s\r\n", ruta);
    rc = main_vm(2, argv);
    fprintf(CONSOLE, "[vmapp] %s terminado rc=%d\r\n", ruta, rc);
    return (rc == 0) ? OK : SYSERR;
}


/**
 * Tarea de arranque centralizada: ejecuta /boot.bc con TinyVM.  El script
 * decide que hebras se crean (shell, netboot, UI) y que servidores se
 * arrancan.  main.c solo crea esta hebra.
 */
/* Sin /boot.bc no hay nadie que cree la shell: montamos una consola minima
 * para poder recuperar el sistema desde el puerto serie.  No es parte del
 * arranque normal; solo se llama cuando el script no existe. */
static void boot_fallback(void)
{
    boot_quiet = 0;                 /* aqui queremos ver todos los avisos */
    fprintf(CONSOLE, "[boot] /boot.bc no encontrado: modo recuperacion\r\n");

    if (SYSERR == ready(create(shell, INITSTK, INITPRIO, "SHELL", 3,
                               CONSOLE, CONSOLE, CONSOLE), RESCHED_NO))
    {
        fprintf(CONSOLE, "[boot] aviso: no se pudo crear SHELL\r\n");
    }
    else
    {
        fprintf(CONSOLE, "[boot] consola lista; recompila con "
                         "'tinycc /boot.tvm -o /boot.bc' y reinicia\r\n");
    }
}

thread bootScriptTask(void)
{
    char *argv[] = { (char *)"tinyvm", (char *)"/boot.bc", NULL };
    int i;
    int rc;

    /* El script vive en la microSD: esperar a que FAT este montada. */
    for (i = 0; i < 15; i++)
    {
        if (fs_mounted() && fs_exists("/boot.bc"))
            break;
        sleep(2000);
    }

    if (!fs_mounted() || !fs_exists("/boot.bc"))
    {
        boot_fallback();
        return SYSERR;
    }

    fprintf(CONSOLE, "[boot] ejecutando /boot.bc\r\n");
    boot_quiet = 1;                 /* callar INFO de daemons durante el script */
    rc = main_vm(2, argv);
    if (rc != 0)
    {
        fprintf(CONSOLE, "[boot] /boot.bc fallo; modo recuperacion\r\n");
        boot_fallback();
        return SYSERR;
    }
    sleep(3000);                /* dejar que los daemons impriman en silencio */
    boot_quiet = 0;
    {
        char ssid[WIFI_RED_SSID];
        char ip[24];
        struct netif *nif = netLookup(getdev("ETH0"));

        wifi_ssid_conectado(ssid, (int)sizeof(ssid));
        if (nif != NULL) netaddrsprintf(ip, &nif->ip);
        else strcpy(ip, "sin red");
        fprintf(CONSOLE, "[boot] WiFi SSID=%s IP=%s\r\n",
                ssid[0] ? ssid : "(desconocido)", ip);
    }
    return OK;
}
