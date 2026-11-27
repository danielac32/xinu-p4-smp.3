/**
 * @file sshServer.c
 *
 * Servidor SSH sobre TCP para Xinu ESP32-P4.  Un unico hilo escucha en el
 * puerto 22; por cada cliente conectado crea un hilo de sesion que hace el
 * handshake, autentica y lanza la shell de Xinu (o el subsistema sftp) sobre
 * el dispositivo SSH asignado.  Asi se pueden tener varias sesiones a la vez:
 * la pila TCP de Xinu no permite varios open() pasivos en el mismo puerto.
 */
/* Embedded Xinu, Copyright (C) 2026.  All rights reserved. */

#include <stdio.h>
#include <stddef.h>
#include <kernel.h>
#include <string.h>
#include <device.h>
#include <tcp.h>
#include <shell.h>
#include <thread.h>
#include <ssh.h>
#include <network.h>

#include <wolfssh/ssh.h>
#include <wolfssh/error.h>
#include <wolfssh/wolfsftp.h>

#include "hostkey.h"

/* Credenciales de bring-up (Definidas en include/ssh.h). */

/* Ventana y paquete maximos del canal.  Los valores por defecto de wolfSSH
 * (128 KiB de ventana) son demasiado grandes para el heap del kernel. */
#define SSH_WINDOW_SZ (16 * 1024)
#define SSH_PACKET_SZ (8 * 1024)

/* TCP del listener, para que `sshd -h' pueda cerrarlo. */
int ssh_listen_tcp = SYSERR;

/* ------------------------------------------------------------------ */
/* Callbacks de E/S: Xinu TCP <-> wolfSSH                              */
/* ------------------------------------------------------------------ */

static int ssh_io_recv(WOLFSSH *ssh, void *buf, word32 sz, void *ctx)
{
    struct sshdev *sd = (struct sshdev *)ctx;
    int n;

    (void)ssh;
    if (sd == NULL)
        return WS_CBIO_ERR_GENERAL;

    n = read(sd->tcpdev, buf, (uint)sz);
    if (n < 0)
        return WS_CBIO_ERR_CONN_CLOSE;
    if (n == 0)
        return WS_CBIO_ERR_CONN_CLOSE;
    return n;
}

static int ssh_io_send(WOLFSSH *ssh, void *buf, word32 sz, void *ctx)
{
    struct sshdev *sd = (struct sshdev *)ctx;
    int n;

    (void)ssh;
    if (sd == NULL)
        return WS_CBIO_ERR_GENERAL;

    n = write(sd->tcpdev, buf, (uint)sz);
    if (n < 0)
        return WS_CBIO_ERR_CONN_CLOSE;
    if (n == 0)
        return WS_CBIO_ERR_WANT_WRITE;
    return n;
}

/* ------------------------------------------------------------------ */
/* Autenticacion por contrasena                                        */
/* ------------------------------------------------------------------ */

static int ssh_user_auth(byte authType, WS_UserAuthData *authData, void *ctx)
{
    const byte *user;
    const byte *pass;
    word32 userSz;
    word32 passSz;

    (void)ctx;

    if (authType != WOLFSSH_USERAUTH_PASSWORD || authData == NULL)
        return WOLFSSH_USERAUTH_FAILURE;

    user = authData->username;
    userSz = authData->usernameSz;
    pass = authData->sf.password.password;
    passSz = authData->sf.password.passwordSz;

    if (user == NULL || pass == NULL)
        return WOLFSSH_USERAUTH_FAILURE;

    if (userSz != (word32)(sizeof(SSH_USER) - 1) ||
        passSz != (word32)(sizeof(SSH_PASS) - 1))
        return WOLFSSH_USERAUTH_FAILURE;

    if (wolfSSH_ConstantCompare(user, (const byte *)SSH_USER, userSz) != 0)
        return WOLFSSH_USERAUTH_FAILURE;
    if (wolfSSH_ConstantCompare(pass, (const byte *)SSH_PASS, passSz) != 0)
        return WOLFSSH_USERAUTH_FAILURE;

    return WOLFSSH_USERAUTH_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* Sesion de un cliente                                                */
/* ------------------------------------------------------------------ */

/* La shell deja los descriptores de su hebra apuntando a su dispositivo;
 * al salir se devuelven los de la consola.  fdesc[] es por hebra en Xinu,
 * asi que dos sesiones no se pisan. */
static thread ssh_shell_entry(int in, int out, int err)
{
    int old_in = stdin, old_out = stdout, old_err = stderr;
    thread ret;

    ret = shell(in, out, err);
    stdin = old_in;
    stdout = old_out;
    stderr = old_err;
    return ret;
}

/* Bucle SFTP: wolfSSH_SFTP_read() bloquea en el callback de E/S hasta que
 * llega un paquete; termina con EOF o error de transporte. */
static void ssh_sftp_worker(WOLFSSH *ssh)
{
    int ret;

    /* wolfSSH_accept() ya corrio el init SFTP cuando devuelve
     * WS_SFTP_COMPLETE; llamar a wolfSSH_SFTP_accept() otra vez daria
     * WS_FATAL_ERROR porque sftpState ya esta en SFTP_DONE. */
    BOOT_INFO("sshd: sftp iniciado\r\n");

    for (;;)
    {
        int err;

        ret = wolfSSH_SFTP_read(ssh);
        err = wolfSSH_get_error(ssh);
        if (ret == WS_EOF || err == WS_EOF || err == WS_DISCONNECT ||
            ret == WS_FATAL_ERROR)
            break;
        if (ret < 0 && err != WS_WANT_READ && err != WS_WANT_WRITE &&
            err != WS_CHAN_RXD && err != WS_REKEYING)
            break;
    }
    BOOT_INFO("sshd: sftp terminado\r\n");
}

/**
 * Hilo de sesion: recibe el TCP ya aceptado, pide un SSHn libre, hace el
 * handshake y atiende la shell o el sftp.  Al terminar libera todo.
 */
static thread ssh_session(int tcpdev, WOLFSSH_CTX *ctx, char *shellname)
{
    int sshdev;
    struct sshdev *sd;
    WOLFSSH *ssh;
    tid_typ tid;
    int ret;

    sshdev = sshAlloc();
    if (SYSERR == sshdev)
    {
        fprintf(CONSOLE, "sshd: sin dispositivos SSH libres\r\n");
        close(tcpdev);
        return SYSERR;
    }
    if (SYSERR == open(sshdev, tcpdev))
    {
        close(tcpdev);
        close(sshdev);
        return SYSERR;
    }

    sd = &sshtab[devtab[sshdev].minor];
    ssh = wolfSSH_new(ctx);
    if (ssh == NULL)
    {
        close(sshdev);
        close(tcpdev);
        return SYSERR;
    }
    sd->ssh = ssh;
    wolfSSH_SetIOReadCtx(ssh, sd);
    wolfSSH_SetIOWriteCtx(ssh, sd);

    ret = wolfSSH_accept(ssh);

    /* WS_SFTP_COMPLETE se comprueba ANTES de filtrar ret != WS_SUCCESS: si
     * no, el compilador deduce que la comparacion siempre es falsa. */
    if (ret == WS_SFTP_COMPLETE)
    {
        BOOT_INFO("sshd: sftp iniciado en %s\r\n", devtab[sshdev].name);
        ssh_sftp_worker(ssh);
        goto cleanup;
    }

    if (ret != WS_SUCCESS)
    {
        fprintf(CONSOLE, "sshd: handshake failed (%d) err=%d\r\n", ret,
                wolfSSH_get_error(ssh));
        goto cleanup;
    }

    BOOT_INFO("sshd: sesion cifrada en %s\r\n", devtab[sshdev].name);

    tid = create((void *)ssh_shell_entry, SSH_SHELL_STK, INITPRIO, shellname,
                 3, sshdev, sshdev, sshdev);
    if (SYSERR == tid)
        goto cleanup;

    recvclr();
    ready(tid, RESCHED_YES);
    while (recvclr() != tid)
    {
        sleep(200);
        control(sshdev, SSH_CTRL_FLUSH, 0, 0);
    }

cleanup:
    wolfSSH_shutdown(ssh);
    wolfSSH_free(ssh);
    sd->ssh = NULL;
    close(sshdev);
    close(tcpdev);
    return OK;
}

/* ------------------------------------------------------------------ */
/* Servidor (unico listener)                                           */
/* ------------------------------------------------------------------ */

/**
 * @ingroup ssh
 *
 * Escucha en @p port sobre @p ethdev.  Por cada cliente lanza un hilo de
 * sesion; el listener sigue aceptando mientras las shells estan activas.
 *
 * @param ethdev    interfaz de red (getdev("ETH0"))
 * @param port      puerto TCP (22 por defecto)
 * @param sshdev    no usado (se reserva un SSHn por cliente)
 * @param shellname nombre del hilo de shell
 * @return SYSERR si no puede arrancar
 */
thread sshServer(int ethdev, int port, ushort sshdev, char *shellname)
{
    WOLFSSH_CTX *ctx;
    struct netif *interface;
    struct netaddr *host;
    int minor = (sshdev < NSSH) ? sshdev : 0;

    (void)minor;

    interface = netLookup(ethdev);
    if (NULL == interface)
        return SYSERR;
    host = &(interface->ip);

    ctx = wolfSSH_CTX_new(WOLFSSH_ENDPOINT_SERVER, NULL);
    if (ctx == NULL)
        return SYSERR;

    wolfSSH_SetIORecv(ctx, ssh_io_recv);
    wolfSSH_SetIOSend(ctx, ssh_io_send);
    wolfSSH_SetUserAuth(ctx, ssh_user_auth);
    wolfSSH_CTX_SetBanner(ctx, "Xinu ESP32-P4 SSH\n");

    if (wolfSSH_CTX_SetWindowPacketSize(ctx, SSH_WINDOW_SZ, SSH_PACKET_SZ)
            != WS_SUCCESS ||
        wolfSSH_CTX_UsePrivateKey_buffer(ctx, ssh_host_key_der,
                SSH_HOST_KEY_DER_LEN, WOLFSSH_FORMAT_ASN1) != WS_SUCCESS)
    {
        fprintf(CONSOLE, "sshd: host key rejected\r\n");
        wolfSSH_CTX_free(ctx);
        return SYSERR;
    }

    for (;;)
    {
        ushort tcpdev;
        tid_typ tid;

        tcpdev = tcpAllocPassive();
        if (SYSERR == (short)tcpdev)
        {
            sleep(100);
            continue;
        }
        ssh_listen_tcp = tcpdev;

        /* open() pasivo bloquea hasta que un cliente conecta. */
        if (open(tcpdev, host, NULL, port, NULL, TCP_PASSIVE) < 0)
        {
            close(tcpdev);
            ssh_listen_tcp = SYSERR;
            sleep(100);
            continue;
        }

        tid = create((void *)ssh_session, SSH_SERVER_STK, INITPRIO,
                     "sshSession", 3, tcpdev, ctx, shellname);
        if (SYSERR == tid)
        {
            close(tcpdev);
            continue;
        }
        ready(tid, RESCHED_YES);
    }

    wolfSSH_CTX_free(ctx);
    return SYSERR;
}
