/* xsh_python.c - Comando 'python': ejecuta un script Python con MicroPython. */
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <kernel.h>
#include <fsutil.h>

extern int micropython_xinu_run(int argc, char **argv);

shellcmd xsh_python(int nargs, char *args[])
{
    int argc;
    char **argv;

    if (nargs == 2 && strcmp(args[1], "--help") == 0)
    {
        printf("Uso: python [script.py [args...]]\n");
        printf("  Sin argumentos abre el REPL. Con script ejecuta el .py desde FAT.\n");
        return OK;
    }

    if (nargs > 1) {
        argc = nargs - 1;
        argv = &args[1];
    } else {
        argc = 0;
        argv = NULL;
    }
    return micropython_xinu_run(argc, argv) == 0 ? OK : SYSERR;
}
