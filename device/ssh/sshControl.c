/**
 * @file sshControl.c
 *
 * control() del dispositivo SSH.  FLUSH ahora si vacia el buffer de salida
 * agregada, igual que telnet; el servidor lo llama mientras la shell espera
 * entrada, asi el prompt aparece sin esperar al siguiente comando.
 */
/* Embedded Xinu, Copyright (C) 2026.  All rights reserved. */

#include <device.h>
#include <ssh.h>

devcall sshControl(device *devptr, int func, long arg1, long arg2)
{
    (void)arg1;
    (void)arg2;

    if (devptr->minor >= NSSH)
        return SYSERR;

    switch (func)
    {
    case SSH_CTRL_FLUSH:
        return sshFlush(devptr);
    case SSH_CTRL_CLRFLAG:
    case SSH_CTRL_SETFLAG:
        return OK;
    default:
        return SYSERR;
    }
}
