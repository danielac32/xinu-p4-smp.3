/*
 * native_net.c — natives de esp32p4.Net para el ESP32-P4.
 *
 * Mínimo por ahora: la IPv4 de la interfaz y el estado del enlace.  ETH0 es
 * el ESP32-C6 presentado como netif por device/espeth-esp32p4, así que el
 * enlace no se lee de un registro PHY (como el W5500 del S3) sino de
 * espethLinkIsUp(), que es el AND del transporte SDIO montado y la asociación
 * STA del C6.
 */
/* Embedded Xinu, ported to ESP32-P4. */

#include <kernel.h>
#include <stdio.h>
#include <string.h>
#include <thread.h>
#include <device.h>
#include <monitor.h>
#include <network.h>
#include <espeth.h>

#include "simple_jvm.h"
#include "java_lib.h"
#include "jvm_io.h"

/* esp32p4.Net.ip(): la IPv4 de la interfaz, como String Java. */
int esp32p4_net_ip(StackFrame *stack, SimpleConstantPool *p, char *type)
{
    struct netif *iface = netLookup(ETH0);
    char buf[32];

    (void)p;
    (void)type;
    if (iface != NULL)
    {
        netaddrsprintf(buf, &iface->ip);
    }
    else
    {
        strcpy(buf, "0.0.0.0");
    }
    pushObj(stack, heap_new_string(buf));
    return 0;
}

/* esp32p4.Net.isConnected(): 1 cuando el C6 tiene enlace. */
int esp32p4_net_isConnected(StackFrame *stack, SimpleConstantPool *p,
                            char *type)
{
    (void)p;
    (void)type;
    pushInt(stack, espethLinkIsUp() ? 1 : 0);
    return 0;
}

/* Calidad de la señal del STA del C6, 0..100 o -1 si falla la RPC.
 * Mismo calculo que ui/ui_dashboard.c usa para las 4 barras del drawer. */
extern int wifiSignalRead(int32 *rssi, uint32 *channel);
extern int wifiSignalQuality(int32 rssi);

int esp32p4_net_signalQuality(StackFrame *stack, SimpleConstantPool *p, char *type)
{
    int32 rssi = 0;
    uint32 channel = 0;
    int q = -1;

    (void)p; (void)type;
    if (OK == wifiSignalRead(&rssi, &channel))
        q = wifiSignalQuality(rssi);
    pushInt(stack, q);
    return 0;
}
