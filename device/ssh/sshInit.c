/**
 * @file sshInit.c
 *
 * Inicializa la tabla de dispositivos SSH.  El semaforo killswitch se crea
 * una sola vez (minor 0) y lo comparten las cuatro instancias; es el mismo
 * esquema que usa el dispositivo telnet.
 */
/* Embedded Xinu, Copyright (C) 2026.  All rights reserved. */

#include <stddef.h>
#include <device.h>
#include <conf.h>
#include <semaphore.h>
#include <ssh.h>

struct sshdev sshtab[NSSH];

devcall sshInit(device *devptr)
{
    struct sshdev *sptr;

    if (devptr->minor >= NSSH)
        return SYSERR;

    sptr = &sshtab[devptr->minor];
    sptr->phw = NULL;
    sptr->tcpdev = 0;
    sptr->flags = 0;
    sptr->ssh = NULL;
    sptr->ctx = NULL;
    sptr->icount = 0;
    sptr->ieof = FALSE;
    sptr->skip_lf = FALSE;
    sptr->idelim = FALSE;
    sptr->ostart = 0;
    sptr->isem = SYSERR;
    sptr->osem = SYSERR;
    sptr->state = SSH_STATE_FREE;

    if (0 == devptr->minor)
    {
        sptr->killswitch = semcreate(0);
        if (SYSERR == sptr->killswitch)
            return SYSERR;
    }
    else
    {
        sptr->killswitch = sshtab[0].killswitch;
    }

    return OK;
}
