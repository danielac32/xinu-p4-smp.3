/* xsh_berry.c — comando `berry': ejecuta un script .bec en una hebra propia. */
/* Embedded Xinu, Copyright (C) 2026.  All rights reserved. */

#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <kernel.h>
#include <thread.h>
#include <shell.h>

extern thread berryTask(char *path);

#define BERRY_PATH_MAX 128

static void berry_usage(const char *cmd)
{
    printf("Uso: %s [--help] <script.bec>\n", cmd);
    printf("  Ejecuta un bytecode Berry desde / (o una ruta absoluta).\n");
    printf("  Las apps se importan desde /apps/*.bec.\n");
}

shellcmd xsh_berry(int nargs, char *args[])
{
    char path[BERRY_PATH_MAX];
    tid_typ child;

    if (nargs == 2 && (strcmp(args[1], "--help") == 0 ||
                       strcmp(args[1], "-h") == 0))
    {
        berry_usage(args[0]);
        return SHELL_OK;
    }
    if (nargs != 2)
    {
        berry_usage(args[0]);
        return SHELL_ERROR;
    }

    if (args[1][0] == '/')
        strlcpy(path, args[1], sizeof(path));
    else
        snprintf(path, sizeof(path), "/%s", args[1]);

    child = create(berryTask, BERRY_STK, INITPRIO, "BERRY", 1, path);
    if (SYSERR == (int)child)
    {
        printf("berry: no se pudo crear la hebra\r\n");
        return SHELL_ERROR;
    }
    thrtab[child].fdesc[0] = stdin;
    thrtab[child].fdesc[1] = stdout;
    thrtab[child].fdesc[2] = stderr;
    ready(child, RESCHED_YES);

    while (receive() != child)
        ;
    return SHELL_OK;
}
