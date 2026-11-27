/**
 * seguridadServer.c - maestro de seguridad UDP para Xinu ESP32-P4.
 *
 * Escucha datagramas de texto en el puerto 4211 (mismo protocolo que el
 * Arduino MAESTRO_SEGURIDAD) y mantiene un estado compartido con 6 zonas PIR:
 *
 *   INFO;...;IP=a.b.c.d;RSSI=dbm;UP=seg
 *   EST;nombre;ARM=x;CAL=y;z1;...;z6;CNT=a,b,c,d,e,f;UP=seg;RSSI=dbm
 *   EV;nombre;zona;act
 *
 * Mientras no se conozca la IP del nodo emite un broadcast "info" cada 5 s,
 * igual que el sketch de Arduino.
 */
/* Embedded Xinu, Copyright (C) 2026.  All rights reserved. */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stddef.h>
#include <device.h>
#include <network.h>
#include <udp.h>
#include <timer.h>
#include <kernel.h>
#include "seguridad.h"

static struct seguridad_estado S;
static semaphore segsem = SYSERR;
static bool servidor_vivo = FALSE;
/* Mismo tamano que el udpserver de referencia: pseudo-header + UDP + payload. */
static uchar rxbuf[sizeof(struct udpPseudoHdr) + UDP_HDR_LEN + UDP_MAX_DATALEN];

static void lock_state(void)   { if (segsem != SYSERR) wait(segsem); }
static void unlock_state(void) { if (segsem != SYSERR) signal(segsem); }

int seguridadInit(void)
{
    if (segsem == SYSERR)
    {
        segsem = semcreate(1);
        if (segsem == SYSERR)
            return SYSERR;
    }
    memset(&S, 0, sizeof(S));
    S.calibrando = TRUE;
    return OK;
}

bool seguridadActivo(void)
{
    return servidor_vivo;
}

void seguridadSnapshot(struct seguridad_estado *out)
{
    int i;

    if (out == NULL)
        return;
    lock_state();
    *out = S;
    /* Conexion = ha llegado algun datagrama en los ultimos 10 s.  No depende
     * de que el paquete dijera INFO (el PIR puede mandar solo EST/EV). */
    {
        bool recibiendo = (S.ultimoRxMs != 0) &&
                          ((millis() - S.ultimoRxMs) <= SEG_TIMEOUT_MS);
        out->ipConocida = recibiendo;
        S.ipConocida = recibiendo;
    }
    unlock_state();
    (void)i;
}

/* ---- parser de texto:分割 por ';' sin strtok_r ---------------------- */

static char *next_field(char **p)
{
    char *s = *p;
    char *e;

    if (s == NULL || *s == '\0')
        return NULL;
    e = strchr(s, ';');
    if (e != NULL)
    {
        *e = '\0';
        *p = e + 1;
    }
    else
    {
        *p = s + strlen(s);
    }
    return s;
}

static int parse_ip(const char *s, uchar ip[4])
{
    unsigned int a, b, c, d;
    char tmp[40];

    if (s == NULL)
        return SYSERR;
    strncpy(tmp, s, sizeof(tmp) - 1);
    tmp[sizeof(tmp) - 1] = '\0';
    if (sscanf(tmp, "%u.%u.%u.%u", &a, &b, &c, &d) != 4)
        return SYSERR;
    ip[0] = (uchar)a;
    ip[1] = (uchar)b;
    ip[2] = (uchar)c;
    ip[3] = (uchar)d;
    return OK;
}

static ulong to_ulong(const char *s)
{
    ulong v = 0;
    if (s == NULL) return 0;
    while (*s >= '0' && *s <= '9') v = v * 10 + (ulong)(*s++ - '0');
    return v;
}

static int value_after_eq(const char *s)
{
    const char *eq;
    if (s == NULL)
        return 0;
    eq = strchr(s, '=');
    return atoi(eq ? eq + 1 : s);
}

static void procesar_linea(char *linea)
{
    char *p = linea;
    char *tipo;
    int i;

    /* recortar CR/LF */
    i = (int)strlen(linea);
    while (i > 0 && (linea[i - 1] == '\r' || linea[i - 1] == '\n' ||
                     linea[i - 1] == ' '))
        linea[--i] = '\0';
    if (i == 0)
        return;

    tipo = next_field(&p);
    if (tipo == NULL)
        return;

    /* Ignorar el "info" de descubrimiento que emiten otros maestros: no es
     * estado del PIR y no debe contarse como conexion ni cortar nuestro
     * propio broadcast. */
    if (0 != strcmp(tipo, "INFO") && 0 != strcmp(tipo, "EST") &&
        0 != strcmp(tipo, "EV"))
        return;

    lock_state();

    if (0 == strcmp(tipo, "INFO"))
    {
        char *t;
        while ((t = next_field(&p)) != NULL)
        {
            if (0 == strncmp(t, "IP=", 3))
            {
                if (parse_ip(t + 3, S.ip) == OK)
                    S.ipConocida = TRUE;
            }
            else if (0 == strncmp(t, "RSSI=", 5))
                S.rssi = strtol(t + 5, NULL, 10);
            else if (0 == strncmp(t, "UP=", 3))
                S.upNodo = to_ulong(t + 3);
        }
    }
    else if (0 == strcmp(tipo, "EST"))
    {
        char *t;
        (void)next_field(&p);                  /* nombre */
        t = next_field(&p);                    /* ARM=x */
        if (t) S.armado = value_after_eq(t) != 0;
        t = next_field(&p);                    /* CAL=y */
        if (t) S.calibrando = value_after_eq(t) != 0;
        for (i = 0; i < SEG_NUM_PIR; i++)
        {
            t = next_field(&p);
            if (t) S.zona[i] = (atoi(t) != 0);
        }
        t = next_field(&p);                    /* CNT=a,b,... */
        if (t)
        {
            char *eq = strchr(t, '=');
            char *q = eq ? eq + 1 : t;
            for (i = 0; i < SEG_NUM_PIR; i++)
            {
                char *num = q;
                char *comma = strchr(q, ',');
                if (comma)
                {
                    *comma = '\0';
                    q = comma + 1;
                }
                if (num && *num)
                    S.contador[i] = to_ulong(num);
                if (!comma)
                    break;
            }
        }
        while ((t = next_field(&p)) != NULL)
        {
            if (0 == strncmp(t, "UP=", 3))
                S.upNodo = to_ulong(t + 3);
            else if (0 == strncmp(t, "RSSI=", 5))
                S.rssi = strtol(t + 5, NULL, 10);
        }
    }
    else if (0 == strcmp(tipo, "EV"))
    {
        int zona, act;
        char *tz, *ta;
        (void)next_field(&p);                  /* nombre */
        tz = next_field(&p);
        ta = next_field(&p);
        zona = tz ? atoi(tz) : 0;
        act = ta ? atoi(ta) : 0;
        if (zona >= 1 && zona <= SEG_NUM_PIR)
        {
            int idx = zona - 1;
            S.zona[idx] = (act != 0);
            if (act)
            {
                S.contador[idx]++;
                S.alarmCnt[idx] = 1;
                S.alarmSeg[idx] = SEG_ALARMA_S;
            }
        }
    }

    S.ultimoRxMs = millis();
    unlock_state();
}

/* ---- servidor -------------------------------------------------------- */

thread seguridadUdpServer(int ethdev, int port)
{
    struct netif *iface;
    struct netaddr bcast;
    ushort rxdev, txdev;
    int n, payloadLen, lastPing = 0, lastTick = 0;
    struct udpPseudoHdr *pseudo;
    struct udpPkt *pkt;

    if (seguridadInit() != OK)
        return SYSERR;

    iface = netLookup(ethdev);
    if (iface == NULL)
        return SYSERR;

    rxdev = udpAlloc();
    txdev = udpAlloc();
    if ((ushort)SYSERR == rxdev || (ushort)SYSERR == txdev)
    {
        if ((ushort)SYSERR != rxdev) close(rxdev);
        if ((ushort)SYSERR != txdev) close(txdev);
        return SYSERR;
    }

    /* PASSIVE para ver el source IP; NOBLOCK para que el bucle siga vivo sin
     * paquetes y pueda gestionar timeout, cuenta atras y broadcast. */
    if (SYSERR == open(rxdev, &iface->ip, NULL, port, 0) ||
        SYSERR == control(rxdev, UDP_CTRL_SETFLAG,
                          UDP_FLAG_PASSIVE | UDP_FLAG_NOBLOCK, 0))
    {
        close(rxdev); close(txdev);
        return SYSERR;
    }

    /* Xinu solo baja a broadcast Ethernet si el destino es el broadcast de
     * la subred (ip | ~mascara), no si es 255.255.255.255. */
    memset(&bcast, 0, sizeof(bcast));
    bcast.type = NETADDR_IPv4;
    bcast.len = IPv4_ADDR_LEN;
    {
        int k;
        for (k = 0; k < IPv4_ADDR_LEN; k++)
            bcast.addr[k] = (uchar)(iface->ip.addr[k] |
                                    (unsigned char)~iface->mask.addr[k]);
    }
    if (SYSERR == open(txdev, &iface->ip, &bcast, port, port))
    {
        close(rxdev); close(txdev);
        return SYSERR;
    }

    servidor_vivo = TRUE;
    BOOT_INFO("seguridad: escuchando UDP %d\r\n", port);

    while (TRUE)
    {
        n = read(rxdev, rxbuf, sizeof(rxbuf));
        if (n > (int)(sizeof(struct udpPseudoHdr) + UDP_HDR_LEN))
        {
            pseudo = (struct udpPseudoHdr *)rxbuf;
            pkt = (struct udpPkt *)(pseudo + 1);
            payloadLen = pkt->len - UDP_HDR_LEN;
            if (payloadLen > 0 &&
                n >= (int)(sizeof(struct udpPseudoHdr) + UDP_HDR_LEN + payloadLen))
            {
                char linea[256];
                int len = payloadLen;
                if (len > (int)sizeof(linea) - 1) len = (int)sizeof(linea) - 1;
                memcpy(linea, pkt->data, (uint)len);
                linea[len] = '\0';
                /* Diagnostico en serie: todo lo que el UDP really recibe. */
                /*printf("[seg udp] %u.%u.%u.%u:%u len=%d [%s]\r\n",
                       (unsigned)pseudo->srcIp[0], (unsigned)pseudo->srcIp[1],
                       (unsigned)pseudo->srcIp[2], (unsigned)pseudo->srcIp[3],
                       (unsigned)pkt->srcPort, payloadLen, linea);*/
                /* Solo el protocolo del PIR cuenta; el "info" de otros
                 * escuchadores NO debe cortar nuestro descubrimiento. */
                if (0 == strncmp(linea, "INFO", 4) ||
                    0 == strncmp(linea, "EST", 3) ||
                    0 == strncmp(linea, "EV", 2))
                {
                    lock_state();
                    if (!S.ipConocida)
                    {
                        memcpy(S.ip, pseudo->srcIp, 4);
                        S.ipConocida = TRUE;
                    }
                    unlock_state();
                    procesar_linea(linea);
                }
            }
        }
        else if (n == SYSERR)
        {
            break;
        }
        else if (n <= 0)
        {
            sleep(10);              /* sin paquetes: no bloquear el bucle */
        }

        /* Descubrimiento y cuenta regresiva de alarmas, cada segundo. */
        if ((lastTick == 0) || ((uint)(millis() - (ulong)lastTick) >= 1000U))
        {
            int i;
            bool conocida;

            lastTick = (int)millis();
            lock_state();
            conocida = S.ipConocida;
            for (i = 0; i < SEG_NUM_PIR; i++)
            {
                if (S.alarmCnt[i] > 0 && S.alarmSeg[i] > 0)
                    S.alarmSeg[i]--;
                if (S.alarmSeg[i] == 0)
                    S.alarmCnt[i] = 0;
            }
            unlock_state();

            if (!conocida &&
                (lastPing == 0 || (uint)(millis() - (ulong)lastPing) >= 5000U))
            {
                lastPing = (int)millis();
                {
                    int wr = write(txdev, (void *)"info", 4);
                    //printf("[seg tx] broadcast info wr=%d srv=%d\r\n",
                    //       wr, (int)servidor_vivo);
                }
            }
        }
    }

    close(txdev);
    close(rxdev);
    servidor_vivo = FALSE;
    return SYSERR;
}
