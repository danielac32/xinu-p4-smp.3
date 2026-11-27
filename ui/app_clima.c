/* =====================================================================
 * app_clima.c — clima real con escena animada.
 *
 * Red:
 *   - Una peticion HTTP a wttr.in en una tarea aparte.  La tarea NUNCA
 *     toca LVGL: solo escribe en buffers globales.
 *   - Timers de LVGL leen esos buffers y actualizan la UI (sin lvgl_lock).
 *   - La hora real sale de la cabecera "Date:" (UTC) ajustada a
 *     Venezuela (UTC-4) y en formato 12 horas.
 *   - DNS por UDP con udpAlloc(): UDP0 lo usa el servidor de netboot.
 *
 * Escena animada segun clima y hora:
 *   - Dia despejado: sol con rayos girando y halo que respira.
 *   - Parcialmente nublado: sol + nubes.
 *   - Nublado / llovizna / lluvia / tormenta: nubes, gotas y relampagos.
 *   - Nieve: copos cayendo.
 *   - Niebla: bandas que se desplazan.
 *   - Noche: luna, estrellas titilando y cielo oscuro.
 *
 * Ciudad: Caracas, Venezuela.
 * ===================================================================== */
#include <stddef.h>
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
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);
LV_FONT_DECLARE(lv_font_montserrat_26);

#define AZUL_TOP   0x1E3A8AUL
#define AZUL_MID   0x2563EBUL
#define AZUL_BOT   0x60A5FAUL
#define BLANCO     0xFFFFFFUL
#define TEXTO      0xEAF2FFUL
#define CLARO      0xD9E7FFUL
#define SOL        0xFDE68AUL
#define SOL2       0xFBBF24UL
#define NUBE_D     0xF1F5F9UL
#define NUBE_N     0x9AA7BCUL
#define NUBE_R     0x8A97ABUL
#define GOTA       0x93C5FDUL
#define LUNA       0xE5E7EBUL
#define LUNA_G     0xCBD5E1UL
#define ESTRELLA   0xFFFFFFUL
#define CARD_BG    0x6C9CE2UL
#define CARD_BD    0x8CB4E8UL
#define PANEL_BG   0x4069A6UL
#define PANEL_BD   0x7796C8UL

#define DNS_PORT   53
#define HTTP_PORT  80
#define NET_STK    (12 * 1024)
#define NDROPS     12
#define NFLAKES    8
#define NSTARS     6

typedef enum {
    W_SUN = 0, W_PARTLY, W_CLOUD, W_RAIN, W_STORM, W_SNOW, W_FOG
} wtype_t;

typedef struct {
    /* fondo */
    lv_obj_t *franja_top, *franja_bot;

    /* escena */
    lv_obj_t *scene;
    lv_obj_t *sunbox, *sun_halo, *sun_core, *rays[8];
    lv_obj_t *moonbox, *moon_halo, *moon_core, *craters[3], *stars[NSTARS];
    lv_obj_t *clouds[3], *cloud_parts[3][4];
    lv_obj_t *drops[NDROPS];
    lv_obj_t *flakes[NFLAKES];
    lv_obj_t *fog[3];
    lv_obj_t *flash;

    int cloud_x[3], cloud_y[3], cloud_speed[3];
    int snow_x[NFLAKES];

    /* datos */
    lv_obj_t *cond, *temp, *grado, *reloj;
    int wtype, night, applied_wt, applied_night;
    int hora24;
    long phase;

    lv_timer_t *reloj_tm, *anim_tm, *net_tm;
} clima_st;

static clima_st *S = NULL;

/* ---- buffers compartidos: escribe la tarea de red, lee el timer de UI ---- */
static volatile int g_net_listo = 0;
static volatile int g_net_busy  = 0;
static char         g_net_temp[40] = "28";
static char         g_net_cond[40] = "Soleado";
static volatile int g_net_tod   = -1;   /* hora de red: seg desde 00:00 */
static volatile int g_net_sync  = 0;    /* contador de sincronizaciones */

/* ---------- constructores de objetos ---------- */

static void limpia(lv_obj_t *o)
{
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_outline_width(o, 0, 0);
    lv_obj_set_style_shadow_width(o, 0, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(o, LV_OBJ_FLAG_EVENT_BUBBLE);
}

static lv_obj_t *caja(lv_obj_t *p, int x, int y, int w, int h, uint32_t c)
{
    lv_obj_t *o = lv_obj_create(p);

    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    limpia(o);
    lv_obj_set_style_bg_color(o, lv_color_hex(c), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    return o;
}

static lv_obj_t *hueco(lv_obj_t *p, int x, int y, int w, int h)
{
    lv_obj_t *o = lv_obj_create(p);

    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    limpia(o);
    lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
    return o;
}

static lv_obj_t *redondo(lv_obj_t *p, int x, int y, int d, uint32_t c)
{
    lv_obj_t *o = caja(p, x, y, d, d, c);

    lv_obj_set_style_radius(o, 999, 0);
    return o;
}

static lv_obj_t *lbl(lv_obj_t *p, int x, int y, const char *t,
                     uint32_t c, const lv_font_t *f, int ancho)
{
    lv_obj_t *l = lv_label_create(p);

    lv_obj_set_pos(l, x, y);
    lv_label_set_text(l, t);
    lv_obj_set_style_text_font(l, f ? f : &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(c), 0);
    if (ancho) {
        lv_obj_set_width(l, ancho);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    }
    lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(l, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(l, LV_OBJ_FLAG_EVENT_BUBBLE);
    return l;
}

static void ver(lv_obj_t *o, int visible)
{
    if (visible)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

/* ---------- DNS minimo sobre UDP ---------- */

static int clima_dns_server(const char *host, const uchar srv[4],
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

    /* udpAlloc() elige un socket libre.  UDP0 lo ocupa el servidor de
     * netboot, asi que normalmente toca UDP1. */
    ud = udpAlloc();
    if (ud == (ushort)SYSERR)
        return SYSERR;
    udpdev = (int)ud;
    if (open(udpdev, &localip, &dns_srv, 0, DNS_PORT) != OK)
        return SYSERR;

    /* udpRead() espera para siempre en su semaforo si no llega respuesta:
     * en modo no bloqueante sondeamos con deadline y cerramos siempre. */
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

static int clima_dns(const char *host, struct netaddr *out)
{
    static const uchar g1[4] = { 8, 8, 8, 8 };
    static const uchar g2[4] = { 1, 1, 1, 1 };

    if (dot2ipv4(host, out) == OK)
        return OK;
    if (clima_dns_server(host, g1, out) == OK)
        return OK;
    return clima_dns_server(host, g2, out);
}

/* ---------- utilidades de texto ---------- */

static void trim(char *s)
{
    int n = (int)strlen(s);

    while (n > 0 && (s[n - 1] == '\r' || s[n - 1] == '\n' ||
                     s[n - 1] == ' ' || s[n - 1] == '\t'))
        s[--n] = '\0';
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n')
        memmove(s, s + 1, strlen(s));

    n = (int)strlen(s);
    while (n > 0 && (s[n - 1] == '\r' || s[n - 1] == '\n' ||
                     s[n - 1] == ' ' || s[n - 1] == '\t'))
        s[--n] = '\0';
}

static void minus(char *dst, const char *src, int max)
{
    int i;

    for (i = 0; i < max - 1 && src[i]; i++)
    {
        char c = src[i];
        if (c >= 'A' && c <= 'Z')
            c = (char)(c + ('a' - 'A'));
        dst[i] = c;
    }
    dst[i] = '\0';
}

/* "Date: Wed, 21 Nov 2026 12:34:56 GMT" -> segundos desde 00:00 en UTC-4 */
static int parse_date(const char *resp)
{
    const char *d = strstr(resp, "Date:");
    int hh, mm, ss, tod, campos = 0;

    if (!d)
        return -1;
    d += 5;
    while (*d == ' ')
        d++;

    while (*d && campos < 4)
    {
        while (*d && *d != ' ')
            d++;
        while (*d == ' ')
            d++;
        campos++;
    }
    if (sscanf(d, "%d:%d:%d", &hh, &mm, &ss) != 3)
        return -1;
    if (hh < 0 || hh > 23 || mm < 0 || mm > 59 || ss < 0 || ss > 60)
        return -1;

    /* Venezuela = UTC-4, sin horario de verano. */
    tod = hh * 3600 + mm * 60 + ss - 4 * 3600;
    if (tod < 0)
        tod += 86400;
    return tod;
}

/* ---------- HTTP GET minimo sobre TCP ---------- */

static int clima_http(char *temp_out, int tempsz, char *cond_out, int condsz)
{
    struct netif *iface;
    struct netaddr localip, remoteip;
    ushort d;
    int dev, sent, total, got_temp = 0;
    static char req[256];
    static char tmp[1024];
    static char resp[3072];

    iface = netLookup(getdev("ETH0"));
    if (!iface)
        return SYSERR;
    netaddrcpy(&localip, &iface->ip);

    if (clima_dns("wttr.in", &remoteip) != OK)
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
    control(dev, TCP_CTRL_RCVTIMEO, 8000, 0);

    snprintf(req, sizeof(req),
             "GET /Caracas?format=%%t%%7C%%C HTTP/1.0\r\n"
             "Host: wttr.in\r\n"
             "User-Agent: xinu-clima\r\n"
             "Connection: close\r\n\r\n");
    sent = write(dev, req, strlen(req));
    if (sent <= 0)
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

        {
            char *bd = strstr(resp, "\r\n\r\n");
            if (bd && strchr(bd + 4, '\n'))
                break;
        }
    }
    close(dev);

    if (total <= 0)
        return SYSERR;

    {
        int tod = parse_date(resp);
        if (tod >= 0)
        {
            g_net_tod = tod;
            g_net_sync++;
        }
    }

    {
        char *body = strstr(resp, "\r\n\r\n");
        if (body)
            body += 4;
        else
            body = resp;

        if (body[0] != '\0')
        {
            char *bar = strchr(body, '|');

            if (bar)
            {
                *bar = '\0';
                if (body[0])
                {
                    strncpy(temp_out, body, tempsz - 1);
                    temp_out[tempsz - 1] = '\0';
                    trim(temp_out);
                    got_temp = 1;
                }
                if (bar[1])
                {
                    strncpy(cond_out, bar + 1, condsz - 1);
                    cond_out[condsz - 1] = '\0';
                    trim(cond_out);
                }
            }
            else if (body[0])
            {
                strncpy(temp_out, body, tempsz - 1);
                temp_out[tempsz - 1] = '\0';
                trim(temp_out);
                got_temp = 1;
            }
        }
    }
    return got_temp ? OK : SYSERR;
}

/* ---------- tarea de red (NUNCA toca LVGL) ---------- */

static void clima_net_task(void *arg)
{
    char temp[40], cond[40];

    (void)arg;
    temp[0] = '\0';
    cond[0] = '\0';

    if (clima_http(temp, sizeof(temp), cond, sizeof(cond)) == OK && temp[0])
    {
        strncpy(g_net_temp, temp, sizeof(g_net_temp) - 1);
        g_net_temp[sizeof(g_net_temp) - 1] = '\0';
        if (cond[0])
        {
            strncpy(g_net_cond, cond, sizeof(g_net_cond) - 1);
            g_net_cond[sizeof(g_net_cond) - 1] = '\0';
        }
    }
    else
    {
        strcpy(g_net_temp, "Sin datos");
        strcpy(g_net_cond, "Sin conexion");
    }

    g_net_listo = 1;
    g_net_busy = 0;
}

/* ---------- clasificacion del clima ---------- */

static int cond_type(const char *c)
{
    char b[48];

    minus(b, c, sizeof(b));
    if (strstr(b, "thunder") || strstr(b, "storm"))
        return W_STORM;
    if (strstr(b, "snow") || strstr(b, "sleet") || strstr(b, "ice") ||
        strstr(b, "blizzard"))
        return W_SNOW;
    if (strstr(b, "rain") || strstr(b, "drizzle") || strstr(b, "shower"))
        return W_RAIN;
    if (strstr(b, "fog") || strstr(b, "mist") || strstr(b, "haze"))
        return W_FOG;
    if (strstr(b, "cloud") || strstr(b, "overcast"))
        return strstr(b, "partly") ? W_PARTLY : W_CLOUD;
    if (strstr(b, "sun") || strstr(b, "clear"))
        return strstr(b, "partly") ? W_PARTLY : W_SUN;
    return W_PARTLY;
}

static const char *cond_es(const char *c, char *buf, int sz)
{
    char b[48];

    minus(b, c, sizeof(b));
    if (strstr(b, "sin "))
    {
        strncpy(buf, c, sz - 1);
        buf[sz - 1] = '\0';
        return buf;
    }
    if (strstr(b, "thunder") || strstr(b, "storm"))
        strcpy(buf, "Tormenta");
    else if (strstr(b, "snow") || strstr(b, "sleet") || strstr(b, "ice") ||
             strstr(b, "blizzard"))
        strcpy(buf, "Nieve");
    else if (strstr(b, "drizzle"))
        strcpy(buf, "Llovizna");
    else if (strstr(b, "rain") || strstr(b, "shower"))
        strcpy(buf, "Lluvia");
    else if (strstr(b, "fog") || strstr(b, "mist") || strstr(b, "haze"))
        strcpy(buf, "Niebla");
    else if (strstr(b, "overcast"))
        strcpy(buf, "Cubierto");
    else if (strstr(b, "partly") && strstr(b, "cloud"))
        strcpy(buf, "Parcialmente nublado");
    else if (strstr(b, "cloud"))
        strcpy(buf, "Nublado");
    else if (strstr(b, "sun") || strstr(b, "clear"))
        strcpy(buf, "Despejado");
    else
    {
        strncpy(buf, c, sz - 1);
        buf[sz - 1] = '\0';
    }
    return buf;
}

/* ---------- escena ---------- */

static void apply_scene(clima_st *s)
{
    int wt = s->wtype;
    int night = s->night;
    int ncloud, i;
    uint32_t top, mid, bot, cloudc;
    uint32_t sunc = (wt == W_PARTLY) ? SOL2 : SOL;

    if (night)                    { top = 0x0A1224UL; mid = 0x16233BUL; bot = 0x2A3A54UL; }
    else if (wt == W_RAIN || wt == W_STORM)
                                  { top = 0x2F3A4AUL; mid = 0x465468UL; bot = 0x71809AUL; }
    else if (wt == W_CLOUD || wt == W_FOG)
                                  { top = 0x3E4C63UL; mid = 0x5B6C85UL; bot = 0x93A3B8UL; }
    else                          { top = AZUL_TOP;   mid = AZUL_MID;   bot = AZUL_BOT;   }

    lv_obj_set_style_bg_color(s->franja_top, lv_color_hex(top), 0);
    lv_obj_set_style_bg_grad_color(s->franja_top, lv_color_hex(mid), 0);
    lv_obj_set_style_bg_color(s->franja_bot, lv_color_hex(mid), 0);
    lv_obj_set_style_bg_grad_color(s->franja_bot, lv_color_hex(bot), 0);

    /* Sol solo de dia y despejado/parcial. */
    ver(s->sunbox, !night && (wt == W_SUN || wt == W_PARTLY));
    lv_obj_set_style_bg_color(s->sun_core, lv_color_hex(sunc), 0);
    lv_obj_set_style_bg_color(s->sun_halo, lv_color_hex(sunc), 0);
    for (i = 0; i < 8; i++)
        lv_obj_set_style_bg_color(s->rays[i], lv_color_hex(sunc), 0);

    /* Luna y estrellas de noche (sin luna si llueve o esta muy cubierto). */
    ver(s->moonbox, night && wt != W_CLOUD && wt != W_RAIN && wt != W_STORM);
    for (i = 0; i < NSTARS; i++)
        ver(s->stars[i], night && wt != W_CLOUD && wt != W_RAIN &&
                            wt != W_STORM);

    if (wt == W_SUN)      ncloud = night ? 1 : 0;
    else if (wt == W_PARTLY) ncloud = 2;
    else if (wt == W_FOG) ncloud = 1;
    else                  ncloud = 3;

    if (wt == W_RAIN || wt == W_STORM)
        cloudc = NUBE_R;
    else if (wt == W_SNOW || wt == W_FOG)
        cloudc = NUBE_D;
    else
        cloudc = night ? NUBE_N : NUBE_D;

    for (i = 0; i < 3; i++)
    {
        int j;
        ver(s->clouds[i], i < ncloud);
        for (j = 0; j < 4; j++)
            lv_obj_set_style_bg_color(s->cloud_parts[i][j], lv_color_hex(cloudc), 0);
    }

    for (i = 0; i < NDROPS; i++)
        ver(s->drops[i], wt == W_RAIN || wt == W_STORM);
    for (i = 0; i < NFLAKES; i++)
        ver(s->flakes[i], wt == W_SNOW);
    for (i = 0; i < 3; i++)
        ver(s->fog[i], wt == W_FOG);

    ver(s->flash, wt == W_STORM);
    lv_obj_set_style_bg_opa(s->flash, LV_OPA_TRANSP, 0);

    s->applied_wt = wt;
    s->applied_night = night;
}

/* ---------- timers de LVGL (contexto UI, sin locks) ---------- */

static int reloj_seen = -1;
static int reloj_base = 0;
static int reloj_elapsed = 0;

static void reloj_tick(lv_timer_t *tm)
{
    clima_st *s = S;
    int tod, h, m, sec, h12;
    char buf[20];

    (void)tm;
    if (!s || !s->reloj)
        return;

    if (g_net_tod >= 0)
    {
        if (reloj_seen != g_net_sync)
        {
            reloj_seen = g_net_sync;
            reloj_base = g_net_tod;
            reloj_elapsed = 0;
        }
        else
        {
            reloj_elapsed++;
        }
        tod = (reloj_base + reloj_elapsed) % 86400;
    }
    else
    {
        reloj_elapsed++;
        tod = reloj_elapsed % 86400;
    }

    s->hora24 = h = tod / 3600;
    m = (tod % 3600) / 60;
    sec = tod % 60;
    h12 = h % 12;
    if (h12 == 0)
        h12 = 12;

    snprintf(buf, sizeof(buf), "%02d:%02d:%02d %s",
             h12, m, sec, h < 12 ? "AM" : "PM");
    lv_label_set_text(s->reloj, buf);
}

static void anim_tick(lv_timer_t *tm)
{
    clima_st *s = S;
    int night, i, x, y;

    (void)tm;
    if (!s)
        return;
    s->phase++;

    night = (g_net_tod >= 0) && (s->hora24 < 6 || s->hora24 >= 18);
    if (night != s->night || s->wtype != s->applied_wt)
    {
        s->night = night;
        apply_scene(s);
    }

    /* Sol: rayos girando y halo que respira. */
    if (!lv_obj_has_flag(s->sunbox, LV_OBJ_FLAG_HIDDEN))
    {
        int p = (int)((s->phase * 5) % 120);

        lv_obj_set_style_transform_angle(s->sunbox,
                                         (lv_coord_t)((s->phase * 3) % 3600), 0);
        if (p > 60)
            p = 120 - p;
        lv_obj_set_style_bg_opa(s->sun_halo, (lv_opa_t)(40 + p), 0);
    }

    /* Luna: halo palpitante. */
    if (!lv_obj_has_flag(s->moonbox, LV_OBJ_FLAG_HIDDEN))
    {
        int p = (int)((s->phase * 3) % 140);

        if (p > 70)
            p = 140 - p;
        lv_obj_set_style_bg_opa(s->moon_halo, (lv_opa_t)(30 + p), 0);
    }

    /* Estrellas titilando. */
    for (i = 0; i < NSTARS; i++)
    {
        int t = (int)((s->phase + i * 13) % 80);

        if (lv_obj_has_flag(s->stars[i], LV_OBJ_FLAG_HIDDEN))
            continue;
        if (t > 40)
            t = 80 - t;
        lv_obj_set_style_bg_opa(s->stars[i], (lv_opa_t)(80 + t * 4), 0);
    }

    /* Nubes a la deriva. */
    for (i = 0; i < 3; i++)
    {
        if (lv_obj_has_flag(s->clouds[i], LV_OBJ_FLAG_HIDDEN))
            continue;
        x = s->cloud_x[i] + s->cloud_speed[i];
        if (x > 340)
            x = -84;
        s->cloud_x[i] = x;
        lv_obj_set_x(s->clouds[i], x);
    }

    /* Lluvia. */
    if (!lv_obj_has_flag(s->drops[0], LV_OBJ_FLAG_HIDDEN))
    {
        for (i = 0; i < NDROPS; i++)
        {
            y = lv_obj_get_y(s->drops[i]) + 5 + (i % 4);
            if (y > 92)
            {
                y = -12 - (i * 5) % 40;
                x = 8 + (int)((s->phase * 7 + i * 53) % 300);
                lv_obj_set_x(s->drops[i], x);
            }
            lv_obj_set_y(s->drops[i], y);
        }
    }

    /* Nieve. */
    if (!lv_obj_has_flag(s->flakes[0], LV_OBJ_FLAG_HIDDEN))
    {
        for (i = 0; i < NFLAKES; i++)
        {
            y = lv_obj_get_y(s->flakes[i]) + 2;
            if (y > 92)
            {
                y = -10 - (i * 9) % 40;
                s->snow_x[i] = 8 + (i * 41 + (int)s->phase / 3) % 304;
            }
            x = s->snow_x[i] + ((int)(s->phase / 2 + i * 7) % 14) - 7;
            lv_obj_set_pos(s->flakes[i], x, y);
        }
    }

    /* Niebla. */
    for (i = 0; i < 3; i++)
    {
        if (lv_obj_has_flag(s->fog[i], LV_OBJ_FLAG_HIDDEN))
            continue;
        x = lv_obj_get_x(s->fog[i]) + 1;
        if (x > 330)
            x = -170;
        lv_obj_set_x(s->fog[i], x);
    }

    /* Relampago ocasional en tormenta. */
    if (!lv_obj_has_flag(s->flash, LV_OBJ_FLAG_HIDDEN))
    {
        int on = (s->phase % 100) < 2;

        lv_obj_set_style_bg_opa(s->flash, on ? LV_OPA_40 : LV_OPA_TRANSP, 0);
    }
}

static void clima_ui_tick(lv_timer_t *tm)
{
    clima_st *s = S;
    char buf[48];

    (void)tm;
    if (!s || !s->temp || !s->cond)
        return;

    if (g_net_listo)
    {
        s->wtype = cond_type(g_net_cond);
        s->applied_wt = -1;
        lv_label_set_text(s->temp, g_net_temp);
        lv_label_set_text(s->cond, cond_es(g_net_cond, buf, sizeof(buf)));
        g_net_listo = 0;
    }
}

/* ---------- acciones de UI ---------- */

static void iniciar_fetch(int mostrar)
{
    tid_typ tid;

    if (!S || g_net_busy)
        return;

    g_net_busy = 1;
    g_net_listo = 0;
    if (mostrar)
    {
        lv_label_set_text(S->temp, "...");
        lv_label_set_text(S->cond, "Consultando");
    }

    tid = create(clima_net_task, NET_STK, INITPRIO, "clima_net", 0);
    if ((int)tid == SYSERR)
    {
        g_net_busy = 0;
        lv_label_set_text(S->temp, "Sin datos");
        lv_label_set_text(S->cond, "Sin memoria");
        return;
    }
    ready(tid, RESCHED_YES);
}

static void fetch_clima(lv_event_t *e)
{
    (void)e;
    iniciar_fetch(1);
}

static void borrar(lv_event_t *e)
{
    clima_st *s = (clima_st *)lv_event_get_user_data(e);

    if (s && s->reloj_tm)
        lv_timer_del(s->reloj_tm);
    if (s && s->anim_tm)
        lv_timer_del(s->anim_tm);
    if (s && s->net_tm)
        lv_timer_del(s->net_tm);
    if (S == s)
        S = NULL;
    g_net_listo = 0;
    if (s)
        psram_free(s);
}

/* ---------- construccion de la escena ---------- */

static void crear_sol(clima_st *s)
{
    int i;
    static const int rx[8] = { 40, 40,  0, 75, 17, 59, 17, 59 };
    static const int ry[8] = {  0, 75, 40, 40, 17, 17, 59, 59 };
    static const int rw[8] = {  4,  4,  9,  9,  7,  7,  7,  7 };
    static const int rh[8] = {  9,  9,  4,  4,  7,  7,  7,  7 };

    s->sunbox = hueco(s->scene, 118, 2, 84, 84);
    lv_obj_set_style_transform_pivot_x(s->sunbox, 42, 0);
    lv_obj_set_style_transform_pivot_y(s->sunbox, 42, 0);

    s->sun_halo = redondo(s->sunbox, 3, 3, 78, SOL);
    lv_obj_set_style_bg_opa(s->sun_halo, LV_OPA_40, 0);
    s->sun_core = redondo(s->sunbox, 11, 11, 62, SOL);
    for (i = 0; i < 8; i++)
    {
        s->rays[i] = caja(s->sunbox, rx[i], ry[i], rw[i], rh[i], SOL);
        if (rw[i] > rh[i])
            lv_obj_set_style_radius(s->rays[i], 999, 0);
    }
}

static void crear_luna(clima_st *s)
{
    s->moonbox = hueco(s->scene, 118, 2, 84, 84);

    s->moon_halo = redondo(s->moonbox, 6, 6, 72, LUNA);
    lv_obj_set_style_bg_opa(s->moon_halo, LV_OPA_20, 0);
    s->moon_core = redondo(s->moonbox, 16, 16, 52, LUNA);
    s->craters[0] = redondo(s->moonbox, 26, 26, 10, LUNA_G);
    s->craters[1] = redondo(s->moonbox, 42, 21, 7, LUNA_G);
    s->craters[2] = redondo(s->moonbox, 39, 46, 8, LUNA_G);

    {
        static const int sx[NSTARS] = { 18, 56, 96, 232, 268, 292 };
        static const int sy[NSTARS] = { 10, 26,  8, 16, 34,  6 };
        int i;

        for (i = 0; i < NSTARS; i++)
        {
            s->stars[i] = redondo(s->scene, sx[i], sy[i], (i & 1) ? 2 : 3,
                                  ESTRELLA);
            lv_obj_set_style_bg_opa(s->stars[i], LV_OPA_80, 0);
        }
    }
}

static void crear_nubes(clima_st *s)
{
    static const int px[4] = {  4, 12, 30, 48 };
    static const int py[4] = { 16,  6,  2, 10 };
    static const int pw[4] = { 64, 24, 24, 20 };
    static const int ph[4] = { 14, 18, 20, 16 };
    int i, j;

    s->cloud_x[0] = -20; s->cloud_y[0] = 2;  s->cloud_speed[0] = 1;
    s->cloud_x[1] = 120; s->cloud_y[1] = 24; s->cloud_speed[1] = 2;
    s->cloud_x[2] = 240; s->cloud_y[2] = 6;  s->cloud_speed[2] = 1;

    for (i = 0; i < 3; i++)
    {
        s->clouds[i] = hueco(s->scene, s->cloud_x[i], s->cloud_y[i], 78, 34);
        for (j = 0; j < 4; j++)
        {
            s->cloud_parts[i][j] = caja(s->clouds[i], px[j], py[j],
                                        pw[j], ph[j], NUBE_D);
            lv_obj_set_style_radius(s->cloud_parts[i][j], 999, 0);
        }
    }
}

static void crear_lluvia(clima_st *s)
{
    int i;

    for (i = 0; i < NDROPS; i++)
    {
        s->drops[i] = caja(s->scene, 8 + i * 24, -20 + (i * 17) % 70,
                           2, 9, GOTA);
        lv_obj_set_style_radius(s->drops[i], 2, 0);
        lv_obj_set_style_bg_opa(s->drops[i], LV_OPA_80, 0);
    }

    for (i = 0; i < NFLAKES; i++)
    {
        s->snow_x[i] = 8 + i * 37;
        s->flakes[i] = redondo(s->scene, s->snow_x[i],
                               -10 + (i * 13) % 80, 5, ESTRELLA);
    }

    for (i = 0; i < 3; i++)
    {
        s->fog[i] = caja(s->scene, -160 + i * 90, 16 + i * 20, 170, 12,
                         ESTRELLA);
        lv_obj_set_style_radius(s->fog[i], 999, 0);
        lv_obj_set_style_bg_opa(s->fog[i], LV_OPA_20, 0);
    }

    s->flash = caja(s->scene, 0, 0, 320, 92, ESTRELLA);
    lv_obj_set_style_bg_opa(s->flash, LV_OPA_TRANSP, 0);
}

lv_obj_t *app_clima(lv_obj_t *parent)
{
    clima_st *s = (clima_st *)psram_malloc(sizeof(*s));
    lv_obj_t *v, *bar, *p, *btn;
    char buf[48];
    static const char *et[3] = { "Humedad", "Viento", "UV" };
    static const char *val[3] = { "65%", "8 km/h", "9 Muy alto" };

    if (!s)
        return NULL;
    memset(s, 0, sizeof(*s));
    S = s;
    s->wtype = W_SUN;
    s->applied_wt = -1;
    s->hora24 = 12;

    v = hueco(parent, 0, 0, 320, 480);
    lv_obj_set_style_bg_color(v, lv_color_hex(AZUL_TOP), 0);
    lv_obj_set_style_bg_opa(v, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(v, borrar, LV_EVENT_DELETE, s);

    s->franja_top = caja(v, 0, 0, 320, 170, AZUL_TOP);
    lv_obj_set_style_bg_grad_color(s->franja_top, lv_color_hex(AZUL_MID), 0);
    lv_obj_set_style_bg_grad_dir(s->franja_top, LV_GRAD_DIR_VER, 0);
    s->franja_bot = caja(v, 0, 170, 320, 310, AZUL_MID);
    lv_obj_set_style_bg_grad_color(s->franja_bot, lv_color_hex(AZUL_BOT), 0);
    lv_obj_set_style_bg_grad_dir(s->franja_bot, LV_GRAD_DIR_VER, 0);

    bar = caja(v, 0, 0, 320, 34, 0x000000UL);
    lv_obj_set_style_bg_opa(bar, LV_OPA_10, 0);
    lbl(bar, 10, 9, "Clima", TEXTO, &lv_font_montserrat_14, 0);
    lbl(bar, 120, 12, "Caracas, Venezuela", CLARO, &lv_font_unscii_8, 0);

    /* Escena animada. */
    s->scene = hueco(v, 0, 40, 320, 92);
    crear_sol(s);
    crear_luna(s);
    crear_nubes(s);
    crear_lluvia(s);

    s->temp = lbl(v, 0, 136, "28", TEXTO, &lv_font_montserrat_26, 300);
    s->grado = redondo(v, 178, 141, 6, TEXTO);
    s->cond = lbl(v, 0, 178, "Despejado", CLARO, &lv_font_montserrat_14, 320);
    lbl(v, 0, 198, "MAX 32 / MIN 22", CLARO, &lv_font_unscii_8, 320);

    for (int i = 0; i < 3; i++)
    {
        int x = 12 + i * 104;
        lv_obj_t *c = caja(v, x, 216, 96, 50, CARD_BG);

        lv_obj_set_style_radius(c, 12, 0);
        lv_obj_set_style_border_width(c, 1, 0);
        lv_obj_set_style_border_color(c, lv_color_hex(CARD_BD), 0);
        lbl(c, 0, 5, et[i], CLARO, &lv_font_unscii_8, 96);
        lbl(c, 0, 24, val[i], BLANCO, &lv_font_montserrat_14, 96);
    }

    p = caja(v, 10, 274, 300, 140, PANEL_BG);
    lv_obj_set_style_radius(p, 16, 0);
    lv_obj_set_style_border_width(p, 1, 0);
    lv_obj_set_style_border_color(p, lv_color_hex(PANEL_BD), 0);
    lbl(p, 10, 8, "Hora de red (Caracas)", CLARO, &lv_font_unscii_8, 280);
    s->reloj = lbl(p, 10, 42, "00:00:00 AM", TEXTO,
                   &lv_font_montserrat_14, 280);

    btn = caja(v, 10, 432, 300, 36, 0x15304AUL);
    lv_obj_set_style_radius(btn, 10, 0);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_border_color(btn, lv_color_hex(0x2C5A82UL), 0);
    lv_obj_add_flag(btn, LV_OBJ_FLAG_CLICKABLE);
    lbl(btn, 0, 10, "Actualizar desde internet", TEXTO,
        &lv_font_montserrat_14, 300);
    lv_obj_add_event_cb(btn, fetch_clima, LV_EVENT_CLICKED, s);

    /* Ultimos datos conocidos (si los hay) y escena inicial. */
    s->wtype = cond_type(g_net_cond);
    s->night = 0;
    apply_scene(s);
    if (g_net_temp[0])
    {
        lv_label_set_text(s->temp, g_net_temp);
        lv_label_set_text(s->cond, cond_es(g_net_cond, buf, sizeof(buf)));
    }

    s->reloj_tm = lv_timer_create(reloj_tick, 1000, s);
    s->anim_tm = lv_timer_create(anim_tick, 50, s);
    s->net_tm = lv_timer_create(clima_ui_tick, 500, s);

    /* Actualiza solo al abrir; la tarea de red no bloquea la UI. */
    iniciar_fetch(0);

    return v;
}
