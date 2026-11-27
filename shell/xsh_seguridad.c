/* xsh_seguridad.c - volcado del estado del maestro de seguridad UDP 4211 */
#include <stdio.h>
#include <timer.h>
#include <shell.h>
#include "seguridad.h"

shellcmd xsh_seguridad(int nargs, char *args[])
{
    struct seguridad_estado e;
    int i;

    (void)nargs; (void)args;
    seguridadSnapshot(&e);

    printf("seguridad: %s", e.ipConocida ? "CONEXION OK" : "SIN CONEXION");
    if (e.ipConocida)
        printf(" (%u.%u.%u.%u)", e.ip[0], e.ip[1], e.ip[2], e.ip[3]);
    printf(" ARM=%s CAL=%s RSSI=%ld UP=%lu RX=%lus SRV=%s\r\n",
           e.armado ? "SI" : "NO", e.calibrando ? "SI" : "NO",
           e.rssi, e.upNodo,
           (e.ultimoRxMs == 0) ? 0UL : (millis() - e.ultimoRxMs) / 1000UL,
           seguridadActivo() ? "SI" : "NO");
    for (i = 0; i < SEG_NUM_PIR; i++)
    {
        printf("  PIR%d %-10s cnt=%lu alarma=%lu:%02lu\r\n", i + 1,
               e.zona[i] ? "MOVIMIENTO" : "reposo", e.contador[i],
               e.alarmSeg[i] / 60, e.alarmSeg[i] % 60);
    }
    return OK;
}
