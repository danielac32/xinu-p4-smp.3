/**
 * @file xsh_sshd.c
 *
 * Comando de shell `sshd`: arranca (o para) el servidor SSH sobre la pila
 * TCP nativa.  Mismo modelo que `telnetserver`, pero el dispositivo de
 * sesion es device/ssh y los datos van cifrados con wolfSSH.
 */
/* Embedded Xinu, Copyright (C) 2026.  All rights reserved. */

#include <stddef.h>
#include <stdio.h>
#include <kernel.h>
#include <stdlib.h>
#include <string.h>
#include <shell.h>
#include <thread.h>
#include <device.h>
#include <ssh.h>
#include <network.h>

#if NSSH
static int argErr(char *command, char *arg)
{
    fprintf(stderr, "%s: missing or invalid argument\n", command);
    fprintf(stderr, "Try %s --help for usage\n", command);
    return SHELL_ERROR;
}

shellcmd xsh_sshd(int nargs, char *args[])
{
    int descrp, port, i, spawntid, nservers, started;
    tid_typ tid;
    semaphore oldkill;
    struct thrent *thrptr;
    char thrname[TNMLEN];

    bzero(thrname, TNMLEN);

    if ((2 == nargs) && (strcmp(args[1], "--help") == 0))
    {
        printf("Usage: %s [-d device] [-p port] [-n count] [-h]\n\n",
               args[0]);
        printf("Description:\n");
        printf("\tSpawns the SSH server (encrypted remote shell)\n");
        printf("Options:\n");
        printf("\t-d device\tdevice to listen on. (default: ETH0)\n");
        printf("\t-p port\t\tport to listen on. (default: 22)\n");
        printf("\t-n count\t(ignorado: un listener atiende hasta NSSH clientes)\n");
        printf("\t-h\t\thalt server.\n");
        printf("\t--help\t\tdisplay this help and exit\n");
        printf("\nCredentials: user '%s', password '%s'\n",
               SSH_USER, SSH_PASS);
        return SHELL_OK;
    }

    /* Parar el servidor: primero las shells, luego los servidores, y por
     * ultimo liberar los TCP/SSH que tuvieran tomados. */
    if ((2 == nargs) && (0 == strcmp(args[1], "-h")))
    {
        oldkill = sshtab[0].killswitch;

        for (i = 0; i < NTHREAD; i++)
        {
            thrptr = &thrtab[i];
            if (THRFREE == thrptr->state)
                continue;
            if (0 == strncmp(thrptr->name, "SSHSHELL", 8))
                kill(i);
        }

        for (i = 0; i < NTHREAD; i++)
        {
            thrptr = &thrtab[i];
            if (THRFREE == thrptr->state)
                continue;
            if ((0 == strncmp(thrptr->name, "sshServ_", 8)) ||
                (0 == strncmp(thrptr->name, "sshSession", 10)) ||
                (0 == strncmp(thrptr->name, "sshSvrKill_", 11)))
                kill(i);
        }

        /* Cerrar el TCP del listener antes que los de las sesiones. */
        if ((ssh_listen_tcp >= TCP0) && (ssh_listen_tcp < TCP0 + NTCP))
            close(ssh_listen_tcp);
        ssh_listen_tcp = SYSERR;

        for (i = 0; i < NSSH; i++)
        {
            int tcpdev = sshtab[i].tcpdev;

            if ((tcpdev >= TCP0) && (tcpdev < TCP0 + NTCP))
                close(tcpdev);
            if (SSH_STATE_FREE != sshtab[i].state)
                close(SSH0 + i);
        }

        if (SYSERR != (int)oldkill)
            semfree(oldkill);
        oldkill = semcreate(0);
        for (i = 0; i < NSSH; i++)
            sshtab[i].killswitch = oldkill;

        return SHELL_OK;
    }

    if (nargs > 7)
    {
        fprintf(stderr, "%s: too many arguments\n", args[0]);
        return SHELL_ERROR;
    }

    descrp = getdev("ETH0");
    port = SSH_PORT;
    nservers = 1;

    for (i = 1; i < nargs; i++)
    {
        if (strcmp(args[i], "-d") == 0)
        {
            i++;
            if (i >= nargs)
                return argErr(args[0], "");
            descrp = getdev(args[i]);
        }
        else if (strcmp(args[i], "-p") == 0)
        {
            i++;
            if (i >= nargs)
                return argErr(args[0], "");
            port = atoi(args[i]);
        }
        else if (strcmp(args[i], "-n") == 0)
        {
            i++;
            if (i >= nargs)
                return argErr(args[0], "");
            nservers = atoi(args[i]);
        }
        else
        {
            return argErr(args[0], args[i]);
        }
    }

    if (isbaddev(descrp))
    {
        fprintf(stderr, "%s: invalid device.\n", args[0]);
        return SHELL_ERROR;
    }

    if (port <= 0 || port > 65535)
    {
        fprintf(stderr, "%s: invalid port\n", args[0]);
        return SHELL_ERROR;
    }

    /* Un solo listener: la pila TCP no admite varios passive-open en el
     * mismo puerto.  Los clientes concurrentes se atienden con un hilo de
     * sesion (y su shell) cada uno, hasta NSSH. */
    if (nservers > 1)
        printf("sshd: un listener, hasta %d sesiones concurrentes\r\n", NSSH);
    nservers = 1;

    started = 0;
    for (i = 0; i < nservers; i++)
    {
        /* El listener no ocupa ningun SSHn: se reservan todos para clientes. */
        spawntid = SSH0;
        sprintf(thrname, "sshServ_%d", i);
        tid = create_on(1, (void *)sshServer, SSH_SERVER_STK, INITPRIO,
                        thrname, 4, descrp, port, spawntid, "SSHSHELL");
        if (SYSERR == tid)
        {
            break;
        }
        ready(tid, RESCHED_YES);
        started++;
    }

    if (started == 0)
    {
        fprintf(stderr, "%s: cannot create server (out of resources)\n",
                args[0]);
        return SHELL_ERROR;
    }

    if (started < nservers)
    {
        fprintf(stderr, "%s: only %d of %d servers could be started\n",
                args[0], started, nservers);
    }

    BOOT_INFO("sshd: listening on port %d (user %s)\r\n", port, SSH_USER);
    return SHELL_OK;
}
#endif /* NSSH */
