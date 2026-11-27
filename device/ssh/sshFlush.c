/**
 * @file sshFlush.c
 *
 * Vacia el buffer de salida del device SSH con una sola llamada a wolfSSH,
 * exactamente igual que telnetFlush().  Se llama desde sshWrite() al llegar
 * '\n' o al llenarse el bloque, desde SSH_CTRL_FLUSH y al cerrar la sesion.
 */
/* Embedded Xinu, Copyright (C) 2026.  All rights reserved. */

#include <stddef.h>
#include <device.h>
#include <interrupt.h>
#include <ssh.h>

devcall sshFlush(device *devptr)
{
    struct sshdev *sptr;
    irqmask im;

    if (devptr->minor >= NSSH)
        return SYSERR;

    sptr = &sshtab[devptr->minor];

    im = disable();
    if (sptr->ssh == NULL || sptr->ostart == 0)
    {
        restore(im);
        return OK;
    }

    if (ssh_stream_send(sptr->ssh, sptr->out, sptr->ostart) < 0)
    {
        restore(im);
        return SYSERR;
    }

    sptr->ostart = 0;
    restore(im);
    return OK;
}
