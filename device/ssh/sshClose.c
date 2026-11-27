/**
 * @file sshClose.c
 *
 * Cierra la sesion SSH.  El objeto WOLFSSH lo libera sshServer() despues de
 * que la shell termine; aqui solo se marca el slot libre.
 */
/* Embedded Xinu, Copyright (C) 2026.  All rights reserved. */

#include <device.h>
#include <interrupt.h>
#include <ssh.h>

devcall sshClose(device *devptr)
{
    struct sshdev *sptr;
    irqmask im;

    /* Igual que telnet: vaciar antes de liberar el semaforo. */
    if (devptr->minor < NSSH)
        (void)sshFlush(devptr);

    if (devptr->minor >= NSSH)
        return SYSERR;

    sptr = &sshtab[devptr->minor];

    im = disable();
    sptr->icount = 0;
    sptr->ieof = FALSE;
    sptr->skip_lf = FALSE;
    sptr->idelim = FALSE;
    sptr->ostart = 0;
    if (sptr->osem != SYSERR)
        semfree(sptr->osem);
    sptr->osem = SYSERR;
    if (sptr->isem != SYSERR)
        semfree(sptr->isem);
    sptr->isem = SYSERR;
    sptr->state = SSH_STATE_FREE;
    sptr->ssh = NULL;
    sptr->ctx = NULL;
    sptr->tcpdev = 0;
    sptr->phw = NULL;
    restore(im);

    return OK;
}
