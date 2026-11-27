/**
 * @file sshPutc.c
 */
/* Embedded Xinu, Copyright (C) 2026.  All rights reserved. */

#include <device.h>
#include <ssh.h>

devcall sshPutc(device *devptr, char ch)
{
    return sshWrite(devptr, &ch, 1);
}
