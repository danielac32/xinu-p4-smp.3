/**
 * @file sshRead.c
 *
 * read() sobre una sesion SSH, siguiendo el patron de device/telnet/telnetRead.c:
 * se acumula una LINEA completa (delimitador CR o LF) antes de entregarsela a
 * la shell, se filtran los no imprimibles y se hace eco inmediato de cada
 * tecla (telnetEcho).  Sin el ensamblado de linea, lexan() tomaria cada tecla
 * como un comando y daria "Syntax error." tras cada pulsacion.
 */
/* Embedded Xinu, Copyright (C) 2026.  All rights reserved. */

#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <device.h>
#include <ssh.h>

#include <wolfssh/ssh.h>
#include <wolfssh/error.h>

extern int ssh_stream_send(void *ssh, const void *buf, unsigned int len);

/* Equivalente a telnetEcho(): el eco se envia en cuanto se recibe la tecla.
 * Se llama SIEMPRE fuera de wolfSSH_stream_read() (esa llamada ya ha
 * devuelto), por lo que no se reentra en la lectura de la libreria. */
static void ssh_echo(device *devptr, struct sshdev *sd, int ch)
{
    if (sd->ssh == NULL)
        return;

    /* La salida pendiente (por ejemplo el prompt) va primero. */
    (void)sshFlush(devptr);

    if (ch == '\b' || ch == 0x7f)
    {
        (void)ssh_stream_send(sd->ssh, "\b \b", 3);
        return;
    }
    if (ch == '\r' || ch == '\n')
    {
        (void)ssh_stream_send(sd->ssh, "\r\n", 2);
        return;
    }
    if (!isprint(ch))
        return;
    (void)ssh_stream_send(sd->ssh, (const unsigned char *)&ch, 1);
}

/* Leer un octeto del canal.  Devuelve SYSERR si el par se cerro. */
static int ssh_getc(struct sshdev *sd)
{
    WOLFSSH *ssh = (WOLFSSH *)sd->ssh;
    unsigned char ch;
    int r;

    if (ssh == NULL)
        return SYSERR;

    for (;;)
    {
        r = wolfSSH_stream_read(ssh, (byte *)&ch, 1);
        if (r == 1)
            return (int)ch;
        if (r == 0)
            return SYSERR;

        switch (wolfSSH_get_error(ssh))
        {
        case WS_WANT_READ:
        case WS_WANT_WRITE:
        case WS_REKEYING:
            continue;
        default:
            return SYSERR;
        }
    }
}

devcall sshRead(device *devptr, void *buf, uint len)
{
    struct sshdev *sd;
    int ch;
    uint n;

    if (devptr->minor >= NSSH || buf == NULL || len == 0)
        return SYSERR;

    sd = &sshtab[devptr->minor];

    if (sd->ieof)
    {
        sd->ieof = FALSE;
        return EOF;
    }

    wait(sd->isem);

    if (0 == sd->icount)
    {
        while ((sd->icount < SSH_IBLEN - 1) && !sd->idelim)
        {
            int index = sd->icount;

            ch = ssh_getc(sd);
            if (SYSERR == ch)
                goto read_err;

            switch (ch)
            {
            case '\r':
                /* Enter en modo raw: equivale a LF.  Si viene seguido de
                 * LF se descarta ese LF (CRLF). */
                sd->in[index] = '\n';
                sd->icount++;
                sd->idelim = TRUE;
                sd->skip_lf = TRUE;         /* ignorar un LF posterior */
                ssh_echo(devptr, sd, ch);
                break;

            case '\n':
                if (sd->skip_lf)
                {
                    sd->skip_lf = FALSE;
                    break;                  /* LF del par CRLF */
                }
                sd->in[index] = ch;
                sd->icount++;
                sd->idelim = TRUE;
                break;                      /* telnetEcho no hace eco del LF */

            case '\b':
            case 0x7f:
                if (sd->icount > 0)
                    sd->icount--;
                ssh_echo(devptr, sd, ch);
                break;

            case 0x04:                      /* Ctrl-D */
                sd->ieof = TRUE;
                sd->idelim = TRUE;
                break;

            default:
                /* Como telnet: solo se guardan los imprimibles. */
                if (isprint(ch))
                {
                    sd->in[index] = (char)ch;
                    sd->icount++;
                }
                ssh_echo(devptr, sd, ch);
                break;
            }
        }
    }

    signal(sd->isem);

    /* Copiar la linea al buffer del shell. */
    n = (len < sd->icount) ? len : sd->icount;
    memcpy(buf, sd->in, n);
    sd->icount -= n;
    if (sd->icount > 0)
        memmove(sd->in, sd->in + n, sd->icount);
    else
        sd->idelim = FALSE;

    return (devcall)n;

read_err:
    signal(sd->isem);
    sd->ieof = TRUE;
    sd->idelim = TRUE;
    return EOF;
}
