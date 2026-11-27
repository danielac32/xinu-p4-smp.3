/**
 * @file sshWrite.c
 *
 * write() sobre una sesion SSH: agrega la salida en el buffer del device,
 * como hace telnetWrite().  wolfSSH solo ve bloques, no caracteres sueltos:
 * antes, sshPutc() entregaba 1 byte por llamada y eso producia un paquete
 * cifrado por caracter (con hexdump por SSH se notaba en la UI).
 */
/* Embedded Xinu, Copyright (C) 2026.  All rights reserved. */

#include <device.h>
#include <stddef.h>
#include <ssh.h>

#include <wolfssh/ssh.h>
#include <wolfssh/error.h>

/* Envia un bloque completo manejando WANT_WRITE/REKEYING. */
int ssh_stream_send(void *ssh, const void *buf, unsigned int len)
{
    WOLFSSH *sshp = (WOLFSSH *)ssh;
    const unsigned char *p = (const unsigned char *)buf;
    unsigned int done = 0;

    if (sshp == NULL || buf == NULL)
        return SYSERR;
    if (len == 0)
        return 0;

    while (done < len)
    {
        int n = wolfSSH_stream_send(sshp, (byte *)p + done,
                                    (word32)(len - done));

        if (n > 0)
        {
            done += (uint)n;
            continue;
        }
        if (n == 0)
            break;

        switch (wolfSSH_get_error(sshp))
        {
        case WS_WANT_READ:
        case WS_WANT_WRITE:
        case WS_REKEYING:
            continue;
        default:
            return (done > 0) ? (int)done : SYSERR;
        }
    }

    return (int)done;
}

devcall sshWrite(device *devptr, void *buf, uint len)
{
    struct sshdev *sptr;
    const unsigned char *p = (const unsigned char *)buf;
    uint count = 0;
    int ret;

    if (devptr->minor >= NSSH || buf == NULL || len == 0)
        return SYSERR;

    sptr = &sshtab[devptr->minor];
    if (sptr->state != SSH_STATE_OPEN || sptr->ssh == NULL ||
        sptr->osem == SYSERR)
    {
        return SYSERR;
    }

    wait(sptr->osem);

    while (count < len)
    {
        unsigned char ch = p[count++];

        /* Deja sitio para el CRLF que anade '\n'. */
        if (sptr->ostart >= SSH_OBLEN - 2)
        {
            if (SYSERR == sshFlush(devptr))
            {
                signal(sptr->osem);
                return SYSERR;
            }
        }

        if (ch == '\n')
        {
            sptr->out[sptr->ostart++] = '\r';
            sptr->out[sptr->ostart++] = '\n';
            ret = sshFlush(devptr);
        }
        else
        {
            sptr->out[sptr->ostart++] = ch;
            ret = OK;
        }

        if (ret == SYSERR)
        {
            signal(sptr->osem);
            return SYSERR;
        }
    }

    signal(sptr->osem);
    return (devcall)count;
}
