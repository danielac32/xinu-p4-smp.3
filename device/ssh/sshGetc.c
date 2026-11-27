/**
 * @file sshGetc.c
 */
/* Embedded Xinu, Copyright (C) 2026.  All rights reserved. */

#include <device.h>
#include <ssh.h>

devcall sshGetc(device *devptr)
{
    unsigned char ch;
    int n = sshRead(devptr, &ch, 1);

    if (n <= 0)
        return SYSERR;
    return (devcall)ch;
}
