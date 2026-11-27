/**
 * @file ssh.h
 *
 * Dispositivo SSH (servidor) para Xinu.  Es el equivalente cifrado del
 * dispositivo telnet: la shell del kernel lee y escribe sobre el, y por
 * debajo wolfSSH habla el protocolo con el cliente a traves de un TCP.
 */
/* Embedded Xinu, Copyright (C) 2026.  All rights reserved. */

#ifndef _SSH_H_
#define _SSH_H_

#include <device.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdbool.h>
#include <semaphore.h>
#include <thread.h>

#define SSH_PORT        22
#define SSH_IBLEN       160             /* una linea de la shell */
#define SSH_OBLEN       128             /* bloque de salida (como telnet) */

/* Pilas de las hebras.  El servidor solo hace el handshake y espera; la
 * shell es la que necesita espacio (misma pila que la shell de telnet). */
#define SSH_SERVER_STK  32768
#define SSH_SHELL_STK   16384

/* Estados del dispositivo. */
#define SSH_STATE_FREE  0
#define SSH_STATE_ALLOC 1
#define SSH_STATE_OPEN  2

/* control() */
#define SSH_CTRL_FLUSH   1
#define SSH_CTRL_CLRFLAG 2
#define SSH_CTRL_SETFLAG 3

/* Credenciales de bring-up del servidor (usuario/contrasena). */
#define SSH_USER "xinu"
#define SSH_PASS "xinu"

struct sshdev
{
    device *phw;                /**< dispositivo TCP subyacente          */
    ushort tcpdev;              /**< numero de dispositivo TCP          */
    uchar state;                /**< SSH_STATE_*                        */
    uchar flags;
    semaphore killswitch;

    void *ssh;                  /**< WOLFSSH* de la sesion activa       */
    void *ctx;                  /**< WOLFSSH_CTX* del servidor          */

    char in[SSH_IBLEN];         /**< linea en construccion              */
    uint icount;                /**< bytes pendientes en `in'           */
    bool ieof;                  /**< Ctrl-D / FIN recibido              */
    bool idelim;                /**< linea terminada (como telnet)      */
    bool skip_lf;               /**< ignorar el LF que sigue a un CR     */
    semaphore isem;             /**< serializa la linea de entrada      */

    /* Salida agregada: el pattern de telnet.  Sin esto, sshPutc()
     * entregaba 1 char a sshWrite() y wolfSSH cifraba un paquete por
     * caracter (hexdump por SSH se comia el BKL y la UI). */
    char out[SSH_OBLEN];        /**< bloque de salida pendiente         */
    uint ostart;                /**< bytes ocupados en `out'            */
    semaphore osem;             /**< serializa la salida                */
};

extern struct sshdev sshtab[];
extern int ssh_listen_tcp;

int sshAlloc(void);
devcall sshInit(device *);
devcall sshOpen(device *, va_list);
devcall sshClose(device *);
devcall sshRead(device *, void *, uint);
devcall sshWrite(device *, void *, uint);
devcall sshFlush(device *);
devcall sshGetc(device *);
devcall sshPutc(device *, char);
devcall sshControl(device *, int, long, long);
thread sshServer(int, int, ushort, char *);
int ssh_stream_send(void *ssh, const void *buf, unsigned int len);

#endif                          /* _SSH_H_ */
