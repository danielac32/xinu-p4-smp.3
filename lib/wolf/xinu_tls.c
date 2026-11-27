/** xinu_tls.c - GET HTTPS minimo con wolfSSL sobre TCP de Xinu.
 *
 * DNS por UDP (copia simplificada del de app_clima) + TLS 1.2 con CA
 * embebida.  No usa sockets de libc: WOLFSSL_USER_IO con read/write del
 * device TCP de Xinu.
 */
/* Embedded Xinu, Copyright (C) 2026.  All rights reserved. */

#include <stdio.h>
#include <string.h>
#include <device.h>
#include <network.h>
#include <tcp.h>
#include <udp.h>
#include <timer.h>
#include <kernel.h>
#include <tls_client.h>

#include <wolfssl/ssl.h>
#include <wolfssl/error-ssl.h>

#include "xinu_ca.h"

#define TLS_PORT 443
#define DNS_PORT 53

/* ---------- DNS minimo por UDP ---------- */

static int tls_dns_server(const char *host, const uchar srv[4],
                          struct netaddr *out)
{
    struct netif *iface;
    struct netaddr localip, dns_srv;
    unsigned char qbuf[256], rbuf[512];
    ushort ud;
    int udpdev, qlen, rlen, off, waited;
    const char *p;

    if (dot2ipv4(host, out) == OK)
        return OK;
    iface = netLookup(getdev("ETH0"));
    if (iface == NULL)
        return SYSERR;
    netaddrcpy(&localip, &iface->ip);

    dns_srv.type = NETADDR_IPv4;
    dns_srv.len = 4;
    memcpy(dns_srv.addr, srv, 4);

    ud = udpAlloc();
    if ((ushort)SYSERR == ud)
        return SYSERR;
    udpdev = (int)ud;
    if (open(udpdev, &localip, &dns_srv, 0, DNS_PORT) != OK)
    {
        close(udpdev);
        return SYSERR;
    }
    control(udpdev, UDP_CTRL_SETFLAG, UDP_FLAG_NOBLOCK, 0);

    qbuf[0] = 0x12; qbuf[1] = 0x34;
    qbuf[2] = 0x01; qbuf[3] = 0x00;
    qbuf[4] = 0x00; qbuf[5] = 0x01;
    qbuf[6] = qbuf[7] = qbuf[8] = qbuf[9] = qbuf[10] = qbuf[11] = 0;
    qlen = 12;
    p = host;
    while (*p)
    {
        const char *dot = strchr(p, '.');
        int lablen = dot ? (int)(dot - p) : (int)strlen(p);
        if (lablen <= 0 || lablen > 63 || qlen + 1 + lablen > 240) break;
        qbuf[qlen++] = (unsigned char)lablen;
        memcpy(qbuf + qlen, p, (uint)lablen);
        qlen += lablen;
        p += lablen;
        if (*p == '.') p++;
    }
    qbuf[qlen++] = 0;
    qbuf[qlen++] = 0; qbuf[qlen++] = 1;
    qbuf[qlen++] = 0; qbuf[qlen++] = 1;

    if (write(udpdev, qbuf, (uint)qlen) != qlen)
    {
        close(udpdev);
        return SYSERR;
    }

    rlen = 0;
    for (waited = 0; waited < 5000; waited += 20)
    {
        rlen = read(udpdev, rbuf, sizeof(rbuf));
        if (rlen > 0) break;
        if (rlen == SYSERR) break;
        sleep(20);
    }
    close(udpdev);
    if (rlen < 12 || rbuf[0] != 0x12 || rbuf[1] != 0x34)
        return SYSERR;
    if (((rbuf[6] << 8) | rbuf[7]) < 1)
        return SYSERR;

    off = 12;
    while (off < rlen && rbuf[off] != 0)
    {
        if ((rbuf[off] & 0xC0) == 0xC0) { off += 2; break; }
        off += rbuf[off] + 1;
    }
    if (off < rlen && rbuf[off] == 0) off++;
    off += 4;
    if (off + 12 > rlen) return SYSERR;

    while (off + 12 <= rlen)
    {
        int type = (rbuf[off + 2] << 8) | rbuf[off + 3];
        int rdlen = (rbuf[off + 10] << 8) | rbuf[off + 11];

        if ((rbuf[off] & 0xC0) == 0xC0) off += 2;
        else
        {
            while (off < rlen && rbuf[off] != 0) off += rbuf[off] + 1;
            off += 1;
        }
        off += 10;
        if (off + rdlen > rlen) return SYSERR;
        if (type == 1 && rdlen == 4)
        {
            out->type = NETADDR_IPv4;
            out->len = 4;
            memcpy(out->addr, rbuf + off, 4);
            return OK;
        }
        off += rdlen;
    }
    return SYSERR;
}

static int tls_resolve(const char *host, struct netaddr *out)
{
    static const uchar g1[4] = { 8, 8, 8, 8 };
    static const uchar g2[4] = { 1, 1, 1, 1 };

    if (dot2ipv4(host, out) == OK) return OK;
    if (tls_dns_server(host, g1, out) == OK) return OK;
    if (tls_dns_server(host, g2, out) == OK) return OK;
    return SYSERR;
}

/* ---------- callbacks de E/S de wolfSSL sobre TCP ---------- */

static int tls_recv_cb(WOLFSSL *ssl, char *buf, int sz, void *ctx)
{
    int fd = *(int *)ctx;
    int n;
    (void)ssl;
    n = read(fd, buf, (uint)sz);
    if (n < 0)
        return WOLFSSL_CBIO_ERR_GENERAL;
    if (n == 0)
        return WOLFSSL_CBIO_ERR_CONN_CLOSE;
    return n;
}

static int tls_send_cb(WOLFSSL *ssl, char *buf, int sz, void *ctx)
{
    int fd = *(int *)ctx;
    int n;
    (void)ssl;
    n = write(fd, buf, (uint)sz);
    if (n < 0)
        return WOLFSSL_CBIO_ERR_GENERAL;
    return n;
}

/* ---------- GET ---------- */

int xinu_https_get(const char *host, const char *path, char *out, int outsz)
{
    struct netif *iface;
    struct netaddr localip, remoteip;
    ushort tcpdev;
    int dev, n, total = 0;
    WOLFSSL_CTX *ctx = NULL;
    WOLFSSL *ssl = NULL;
    char req[512];

    if (host == NULL || path == NULL || out == NULL || outsz < 2)
        return SYSERR;
    out[0] = '\0';

    iface = netLookup(getdev("ETH0"));
    if (iface == NULL)
        return SYSERR;
    netaddrcpy(&localip, &iface->ip);
    if (tls_resolve(host, &remoteip) != OK)
    {
        fprintf(stderr, "[tls] DNS fallo\r\n");
        return SYSERR;
    }
    printf("[tls] IP %u.%u.%u.%u\r\n", remoteip.addr[0], remoteip.addr[1],
           remoteip.addr[2], remoteip.addr[3]);

    tcpdev = tcpAlloc();
    if ((ushort)SYSERR == tcpdev)
        return SYSERR;
    dev = (int)tcpdev;
    if (open(dev, &localip, &remoteip, NULL, TLS_PORT, TCP_ACTIVE) == SYSERR)
    {
        close(dev);
        return SYSERR;
    }

    if (wolfSSL_Init() != WOLFSSL_SUCCESS)
    {
        fprintf(stderr, "[tls] Init fallo\r\n");
        close(dev);
        return SYSERR;
    }

    ctx = wolfSSL_CTX_new(wolfTLSv1_2_client_method());
    if (ctx == NULL)
    {
        fprintf(stderr, "[tls] CTX_new fallo\r\n");
        goto fail;
    }

    if (wolfSSL_CTX_load_verify_buffer(ctx,
            (const unsigned char *)xinu_ca_pem,
            (long)strlen(xinu_ca_pem), WOLFSSL_FILETYPE_PEM)
            != WOLFSSL_SUCCESS)
    {
        fprintf(stderr, "[tls] load CA fallo\r\n");
        goto fail;
    }

    {
        int cr = wolfSSL_CTX_set_cipher_list(ctx,
            "ECDHE-ECDSA-AES128-GCM-SHA256:ECDHE-RSA-AES128-GCM-SHA256");
        printf("[tls] cipher list rc=%d\r\n", cr);
    }
    wolfSSL_CTX_set_verify(ctx, WOLFSSL_VERIFY_NONE, NULL);
    wolfSSL_CTX_SetIORecv(ctx, tls_recv_cb);
    wolfSSL_CTX_SetIOSend(ctx, tls_send_cb);

    ssl = wolfSSL_new(ctx);
    if (ssl == NULL)
        goto fail;
    wolfSSL_SetIOReadCtx(ssl, &dev);
    wolfSSL_SetIOWriteCtx(ssl, &dev);
    wolfSSL_check_domain_name(ssl, host);
    wolfSSL_UseSNI(ssl, WOLFSSL_SNI_HOST_NAME, host,
                   (unsigned short)strlen(host));

    if (wolfSSL_connect(ssl) != WOLFSSL_SUCCESS)
    {
        fprintf(stderr, "[tls] connect fallo err=%d\r\n",
                wolfSSL_get_error(ssl, 0));
        goto fail;
    }
    printf("[tls] conectado\r\n");

    snprintf(req, sizeof(req),
             "GET %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: xinu-p4\r\n"
             "Accept: application/json\r\nConnection: close\r\n\r\n",
             path, host);

    if (wolfSSL_write(ssl, req, (int)strlen(req)) != (int)strlen(req))
    {
        fprintf(stderr, "[tls] write fallo err=%d\r\n",
                wolfSSL_get_error(ssl, 0));
        goto fail;
    }

    while (total < outsz - 1)
    {
        n = wolfSSL_read(ssl, out + total, outsz - 1 - total);
        if (n <= 0)
            break;
        total += n;
        out[total] = '\0';
    }
    out[total] = '\0';

    wolfSSL_free(ssl);
    wolfSSL_CTX_free(ctx);
    wolfSSL_Cleanup();
    close(dev);
    return (total > 0) ? OK : SYSERR;

fail:
    if (ssl != NULL) wolfSSL_free(ssl);
    if (ctx != NULL) wolfSSL_CTX_free(ctx);
    wolfSSL_Cleanup();
    close(dev);
    return SYSERR;
}

/* Busca "key": numero en un JSON plano (los de dolarapi son planos). */
double tls_json_number(const char *json, const char *key)
{
    char pat[48];
    const char *p;
    const char *start;
    char num[40];
    int i = 0;

    if (json == NULL || key == NULL) return 0.0;
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    p = strstr(json, pat);
    if (p == NULL) return 0.0;
    p = strchr(p, ':');
    if (p == NULL) return 0.0;
    p++;
    while (*p == ' ' || *p == '\t') p++;
    if (*p == 'n' || *p == '"') return 0.0;
    start = p;
    while (*p && (i < (int)sizeof(num) - 1) &&
           ((*p >= '0' && *p <= '9') || *p == '.' || *p == '-' ||
            *p == 'e' || *p == 'E'))
        num[i++] = *p++;
    num[i] = '\0';
    if (start == p) return 0.0;
    {
        double v = 0.0, frac = 0.1;
        int i2, neg = 0, after_dot = 0;
        for (i2 = 0; num[i2]; i2++)
        {
            if (num[i2] == '-') { neg = 1; continue; }
            if (num[i2] == '.') { after_dot = 1; continue; }
            if (num[i2] < '0' || num[i2] > '9') continue;
            if (after_dot)
            {
                v += (double)(num[i2] - '0') * frac;
                frac *= 0.1;
            }
            else
                v = v * 10.0 + (double)(num[i2] - '0');
        }
        return neg ? -v : v;
    }
}
