/* =====================================================================
 * red_hora.c — sincroniza el reloj del sistema con la cabecera "Date:"
 * de una peticion HTTP minima a wttr.in (ya validada en la app Clima).
 *
 * - DNS por UDP con udpAlloc() (UDP0 lo usa el servidor de netboot).
 * - HTTP/1.0 sobre TCP; solo se leen las cabeceras.
 * - Venezuela = UTC-4, sin horario de verano.
 * - El reloj queda en get_datetime() (segundos desde 1900), asi que el
 *   dashboard y cualquier otra app pueden usarlo.
 * - La tarea de red NO toca LVGL.  El banner se refresca con un timer.
 * ===================================================================== */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <memory.h>
#include <kernel.h>
#include <thread.h>
#include <device.h>
#include <network.h>
#include <ipv4.h>
#include <tcp.h>
#include <udp.h>
#include <timer.h>
#include <date.h>
#include "red_hora.h"

#define DNS_PORT   53
#define HTTP_PORT  80
#define NET_STK    (12 * 1024)
#define RESYNC_MS  (30UL * 60UL * 1000UL)
#define RETRY_MS   (20UL * 1000UL)

static volatile int g_busy = 0;
static volatile int g_ok = 0;
static uint32_t g_next_ms = 0;

static int g_fallos = 0;

/* ---------- DNS minimo ---------- */

static int rh_dns_server(const char *host, const uchar srv[4],
                         struct netaddr *out)
{
    struct netif *iface;
    struct netaddr localip, dns_srv;
    unsigned char qbuf[256];
    static unsigned char rbuf[512];
    ushort ud;
    int udpdev, qlen, rlen, off, waited;
    const char *p;

    if (dot2ipv4(host, out) == OK)
        return OK;

    iface = netLookup(getdev("ETH0"));
    if (!iface)
        return SYSERR;
    netaddrcpy(&localip, &iface->ip);

    dns_srv.type = NETADDR_IPv4;
    dns_srv.len = 4;
    dns_srv.addr[0] = srv[0];
    dns_srv.addr[1] = srv[1];
    dns_srv.addr[2] = srv[2];
    dns_srv.addr[3] = srv[3];

    ud = udpAlloc();
    if (ud == (ushort)SYSERR)
        return SYSERR;
    udpdev = (int)ud;
    if (open(udpdev, &localip, &dns_srv, 0, DNS_PORT) != OK)
    {
        close(udpdev);
        return SYSERR;
    }

    /* udpRead() bloquea para siempre si no llega respuesta: sondeo con
     * deadline y cierre garantizado. */
    if (control(udpdev, UDP_CTRL_SETFLAG, UDP_FLAG_NOBLOCK, 0) == SYSERR)
    {
        close(udpdev);
        return SYSERR;
    }

    qbuf[0] = 0x12; qbuf[1] = 0x34;
    qbuf[2] = 0x01; qbuf[3] = 0x00;
    qbuf[4] = 0x00; qbuf[5] = 0x01;
    qbuf[6] = qbuf[7] = qbuf[8] = qbuf[9] = 0;
    qbuf[10] = qbuf[11] = 0;
    qlen = 12;

    p = host;
    while (*p)
    {
        const char *dot = strchr(p, '.');
        int lablen = dot ? (int)(dot - p) : (int)strlen(p);

        if (lablen <= 0 || lablen > 63 || qlen + 1 + lablen > 240)
            break;
        qbuf[qlen++] = (unsigned char)lablen;
        memcpy(qbuf + qlen, p, lablen);
        qlen += lablen;
        p += lablen;
        if (*p == '.')
            p++;
    }
    qbuf[qlen++] = 0;
    qbuf[qlen++] = 0x00; qbuf[qlen++] = 0x01;
    qbuf[qlen++] = 0x00; qbuf[qlen++] = 0x01;

    if (write(udpdev, qbuf, qlen) != qlen)
    {
        close(udpdev);
        return SYSERR;
    }

    rlen = 0;
    for (waited = 0; waited < 5000; waited += 20)
    {
        rlen = read(udpdev, rbuf, sizeof(rbuf));
        if (rlen > 0)
            break;
        if (rlen == SYSERR)
        {
            rlen = 0;
            break;
        }
        sleep(20);
    }
    close(udpdev);
    if (rlen < 12)
        return SYSERR;
    if (rbuf[0] != 0x12 || rbuf[1] != 0x34)
        return SYSERR;
    if (((rbuf[6] << 8) | rbuf[7]) < 1)
        return SYSERR;

    off = 12;
    while (off < rlen && rbuf[off] != 0)
    {
        if ((rbuf[off] & 0xC0) == 0xC0) { off += 2; break; }
        off += rbuf[off] + 1;
    }
    if (off < rlen && rbuf[off] == 0)
        off++;
    off += 4;                       /* QTYPE + QCLASS */
    if (off + 12 > rlen)
        return SYSERR;

    while (off + 12 <= rlen)
    {
        int type = (rbuf[off + 2] << 8) | rbuf[off + 3];
        int rdlen = (rbuf[off + 10] << 8) | rbuf[off + 11];

        if ((rbuf[off] & 0xC0) == 0xC0)
            off += 2;
        else
        {
            while (off < rlen && rbuf[off] != 0)
                off += rbuf[off] + 1;
            off += 1;
        }
        off += 10;
        if (off + rdlen > rlen)
            return SYSERR;

        if (type == 1 && rdlen == 4)
        {
            out->type = NETADDR_IPv4;
            out->len = 4;
            out->addr[0] = rbuf[off];
            out->addr[1] = rbuf[off + 1];
            out->addr[2] = rbuf[off + 2];
            out->addr[3] = rbuf[off + 3];
            return OK;
        }
        off += rdlen;
    }
    return SYSERR;
}

static int rh_dns(const char *host, struct netaddr *out)
{
    static const uchar g1[4] = { 8, 8, 8, 8 };
    static const uchar g2[4] = { 1, 1, 1, 1 };

    if (dot2ipv4(host, out) == OK)
        return OK;
    if (rh_dns_server(host, g1, out) == OK)
        return OK;
    return rh_dns_server(host, g2, out);
}

/* ---------- fecha ---------- */

static int es_bisiesto(int y)
{
    return (y % 4 == 0 && (y % 100 != 0 || y % 400 == 0));
}

static unsigned long dias_desde_1900(int y, int mes, int dia)
{
    static const int md[12] = { 31, 28, 31, 30, 31, 30,
                                31, 31, 30, 31, 30, 31 };
    unsigned long d = 0;
    int yr, m;

    for (yr = 1900; yr < y; yr++)
        d += es_bisiesto(yr) ? 366UL : 365UL;
    for (m = 1; m < mes; m++)
        d += (unsigned long)md[m - 1] + (m == 2 && es_bisiesto(y) ? 1 : 0);
    d += (unsigned long)(dia - 1);
    return d;
}

static int leer_int(const char **p)
{
    int v = 0, n = 0;

    while (**p >= '0' && **p <= '9')
    {
        v = v * 10 + (**p - '0');
        (*p)++;
        n++;
    }
    return n ? v : -1;
}

/* "Date: Fri, 21 Nov 2026 03:12:34 GMT" -> segundos desde 1900 en UTC-4 */
static int parse_fecha(const char *resp, uint *out)
{
    static const char *meses[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                     "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    const char *d;
    int dia, anio, hh, mm, ss, mes = -1, i;
    unsigned long t;

    d = strstr(resp, "\r\nDate:");
    if (!d)
        d = strstr(resp, "Date:");
    if (!d)
        return SYSERR;
    d = strchr(d, ':');
    if (!d)
        return SYSERR;
    d++;

    while (*d == ' ')
        d++;
    while (*d && *d != ',')
        d++;
    if (*d != ',')
        return SYSERR;
    d++;
    while (*d == ' ')
        d++;

    dia = leer_int(&d);
    if (dia < 1 || dia > 31 || *d != ' ')
        return SYSERR;
    d++;

    for (i = 0; i < 12; i++)
    {
        if (strncmp(d, meses[i], 3) == 0)
        {
            mes = i;
            break;
        }
    }
    if (mes < 0)
        return SYSERR;
    d += 3;
    if (*d != ' ')
        return SYSERR;
    d++;

    anio = leer_int(&d);
    if (anio < 1970 || anio > 2037 || *d != ' ')
        return SYSERR;
    d++;

    hh = leer_int(&d);
    if (hh < 0 || hh > 23 || *d != ':')
        return SYSERR;
    d++;
    mm = leer_int(&d);
    if (mm < 0 || mm > 59 || *d != ':')
        return SYSERR;
    d++;
    ss = leer_int(&d);
    if (ss < 0 || ss > 60)
        return SYSERR;

    t = dias_desde_1900(anio, mes + 1, dia) * 86400UL;
    t += (unsigned long)hh * 3600UL + (unsigned long)mm * 60UL + (unsigned long)ss;
    t -= 4UL * 3600UL;              /* Caracas, UTC-4 */
    *out = (uint)t;
    return OK;
}

/* ---------- HTTP ---------- */

static int red_hora_fetch(uint *out)
{
    static const char req[] =
        "GET /Caracas?format=%t%7C%C HTTP/1.0\r\n"
        "Host: wttr.in\r\n"
        "User-Agent: xinu-dash\r\n"
        "Connection: close\r\n\r\n";
    static char resp[2048];
    struct netif *iface;
    struct netaddr localip, remoteip;
    ushort d;
    int dev, total;
    char tmp[512];

    iface = netLookup(getdev("ETH0"));
    if (!iface)
        return SYSERR;
    netaddrcpy(&localip, &iface->ip);

    if (rh_dns("wttr.in", &remoteip) != OK)
        return SYSERR;

    d = tcpAlloc();
    if (d == (ushort)SYSERR)
        return SYSERR;
    dev = (int)d;

    if (open(dev, &localip, &remoteip, NULL, HTTP_PORT, TCP_ACTIVE) == SYSERR)
    {
        close(dev);
        return SYSERR;
    }
    control(dev, TCP_CTRL_RCVTIMEO, 7000, 0);

    if (write(dev, req, sizeof(req) - 1) <= 0)
    {
        close(dev);
        return SYSERR;
    }

    total = 0;
    resp[0] = '\0';
    while (total < (int)sizeof(resp) - 1)
    {
        int r = read(dev, tmp, sizeof(tmp));

        if (r <= 0)
            break;
        if (total + r > (int)sizeof(resp) - 1)
            r = (int)sizeof(resp) - 1 - total;
        memcpy(resp + total, tmp, r);
        total += r;
        resp[total] = '\0';
        if (strstr(resp, "\r\n\r\n"))
            break;
    }
    close(dev);

    if (total <= 0)
        return SYSERR;
    return parse_fecha(resp, out);
}

/* ---------- tarea de red (sin LVGL) ---------- */

static void red_hora_task(void *arg)
{
    uint dt;

    (void)arg;

    if (red_hora_fetch(&dt) == OK)
    {
        struct time tm;

        set_datetime(dt);
        convertDate(&tm, dt);
        g_ok = 1;
        g_fallos = 0;
        g_next_ms = millis() + RESYNC_MS;
        BOOT_INFO("redhora: %04d-%02d-%02d %02d:%02d:%02d (UTC-4)\r\n",
               1900 + tm.year, tm.month + 1, tm.monthday,
               tm.hour, tm.minute, tm.second);
    }
    else
    {
        g_next_ms = millis() + RETRY_MS;
        if (g_fallos < 3 || (g_fallos % 10) == 0)
            BOOT_INFO("redhora: sin respuesta, reintento en %lu s\r\n",
                   (unsigned long)(RETRY_MS / 1000));
        g_fallos++;
    }

    g_busy = 0;
}

/* ---------- API ---------- */

void red_hora_iniciar(void)
{
    g_next_ms = 0;
    red_hora_poll();
}

void red_hora_poll(void)
{
    tid_typ tid;
    uint32_t now = millis();

    if (g_busy)
        return;
    if ((int32_t)(now - g_next_ms) < 0)
        return;

    g_busy = 1;
    tid = create(red_hora_task, NET_STK, INITPRIO, "redhora", 0);
    if ((int)tid == SYSERR)
    {
        g_busy = 0;
        g_next_ms = now + RETRY_MS;
        return;
    }
    ready(tid, RESCHED_YES);
}

int red_hora_ok(void)
{
    return g_ok;
}
