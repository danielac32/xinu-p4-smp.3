/**
 * @file seguridad.h
 *
 * Estado compartido del maestro de seguridad (6 sensores PIR) recibido por
 * UDP en el puerto 4211, y API del servidor que lo mantiene actualizado.
 */
/* Embedded Xinu, Copyright (C) 2026.  All rights reserved. */

#ifndef _SEGURIDAD_H_
#define _SEGURIDAD_H_

#include <device.h>
#include <semaphore.h>
#include <thread.h>

#define SEG_UDP_PORT      4211
#define SEG_NUM_PIR       6
#define SEG_TIMEOUT_MS    20000UL       /* sin RX -> SIN CONEXION */
#define SEG_ALARMA_S      180UL         /* 3 minutos */

struct seguridad_estado
{
    bool ipConocida;
    uchar ip[4];
    bool armado;
    bool calibrando;
    bool zona[SEG_NUM_PIR];
    ulong contador[SEG_NUM_PIR];
    ulong alarmCnt[SEG_NUM_PIR];
    ulong alarmSeg[SEG_NUM_PIR];
    long rssi;
    ulong upNodo;
    ulong ultimoRxMs;
};

/* Inicializa el estado y el semaforo (se llama una vez al crear el server). */
int seguridadInit(void);

/* Servidor UDP: escucha en @p port sobre @p ethdev (4211 por defecto). */
thread seguridadUdpServer(int ethdev, int port);

/* Copia segura del estado; actualiza timeout y cuentas regresivas. */
void seguridadSnapshot(struct seguridad_estado *out);

/* TRUE si el servidor UDP sigue vivo (para no arrancarlo dos veces). */
bool seguridadActivo(void);

#endif                          /* _SEGURIDAD_H_ */
