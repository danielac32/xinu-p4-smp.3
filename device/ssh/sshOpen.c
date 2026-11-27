/**
 * @file sshOpen.c
 *
 * open(SSHn, tcpdev): asocia la sesion SSH con el dispositivo TCP que el
 * servidor acaba de aceptar.  No hace el handshake; eso lo hace sshServer()
 * con wolfSSH_accept() antes de lanzar la shell.
 */
/* Embedded Xinu, Copyright (C) 2026.  All rights reserved. */

#include <device.h>
#include <interrupt.h>
#include <stdarg.h>
#include <ssh.h>

devcall sshOpen(device *devptr, va_list ap)
{
    struct sshdev *sptr;
    int dvnum;
    irqmask im;

    if (devptr->minor >= NSSH)
        return SYSERR;

    dvnum = va_arg(ap, int);
    if (isbaddev(dvnum))
        return SYSERR;

    sptr = &sshtab[devptr->minor];

    im = disable();
    if (SSH_STATE_OPEN == sptr->state)
    {
        restore(im);
        return SYSERR;
    }
    sptr->tcpdev = (ushort)dvnum;
    sptr->phw = (device *)&devtab[dvnum];
    sptr->flags = 0;
    sptr->icount = 0;
    sptr->ieof = FALSE;
    sptr->skip_lf = FALSE;
    sptr->idelim = FALSE;
    sptr->ostart = 0;
    sptr->osem = semcreate(1);
    if (SYSERR == sptr->osem)
    {
        restore(im);
        return SYSERR;
    }
    sptr->isem = semcreate(1);
    sptr->ssh = NULL;
    sptr->ctx = NULL;
    sptr->state = SSH_STATE_OPEN;
    restore(im);

    return OK;
}
