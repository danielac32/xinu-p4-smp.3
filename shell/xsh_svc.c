#include <services.h>
#include <shell.h>
#include <stdio.h>
#include <string.h>

/* Inspeccion y control de la capa de servicios desde la consola. */
shellcmd xsh_svc(int nargs, char *args[])
{
    if (nargs < 2) { svc_list(); return OK; }
    if (0 == strcmp(args[1], "list")) { svc_list(); return OK; }
    if (nargs < 3) { fprintf(stderr, "svc: falta el nombre\\n"); return SYSERR; }
    if (0 == strcmp(args[1], "start"))  return svc_start(args[2]) == OK ? OK : SYSERR;
    if (0 == strcmp(args[1], "stop"))   return svc_stop(args[2]) == OK ? OK : SYSERR;
    if (0 == strcmp(args[1], "status"))
    {
        int st = svc_status(args[2]);
        printf("%s: %s\\n", args[2], st == 1 ? "activo" : "parado");
        return st == SYSERR ? SYSERR : OK;
    }
    fprintf(stderr, "svc: start|stop|status|list\\n");
    return SYSERR;
}
