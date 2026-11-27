/*
 * berry_data.c — natives de datos para el dashboard Berry: red, batería,
 * hora y uptime.  Mismo origen que los natives del JVM aparcado, pero con
 * la API FFI de Berry (be_pushint/be_pushstring/be_return).
 */
/* Embedded Xinu, Copyright (C) 2026.  All rights reserved. */

#include <kernel.h>
#include <stdio.h>
#include <string.h>
#include <device.h>
#include <clock.h>
#include <timer.h>
#include <date.h>
#include <network.h>
#include <espeth.h>
#include <power.h>
#include <device.h>
#include <fat_filelib.h>
#include <lvgl.h>

#include "berry.h"
#include "src/font/lv_symbol_def.h"

extern void red_hora_iniciar(void);
extern int wifiSignalRead(int32 *rssi, uint32 *channel);
extern int wifiSignalQuality(int32 rssi);

static int l_net_ip(bvm *vm)
{
    struct netif *iface = netLookup(getdev("ETH0"));
    char buf[32];

    if (iface != NULL)
        netaddrsprintf(buf, &iface->ip);
    else
        strcpy(buf, "0.0.0.0");
    be_pushstring(vm, buf);
    be_return(vm);
}

static int l_net_connected(bvm *vm)
{
    struct netif *iface = netLookup(getdev("ETH0"));
    char ip[24];
    int up = 0;

    if (iface != NULL && iface->state == NET_ALLOC)
    {
        netaddrsprintf(ip, &iface->ip);
        up = (strcmp(ip, "0.0.0.0") != 0 && strcmp(ip, "NULL") != 0 &&
              strcmp(ip, "ERROR") != 0);
    }
    be_pushint(vm, up);
    be_return(vm);
}

static int l_wifi_quality(bvm *vm)
{
    int32 rssi = 0;
    uint32 channel = 0;
    int q = -1;

    if (OK == wifiSignalRead(&rssi, &channel))
        q = wifiSignalQuality(rssi);
    be_pushint(vm, q);
    be_return(vm);
}

static int l_power_percent(bvm *vm)
{
    int fd = getdev("/dev/power0");
    int v;

    if (SYSERR == fd)
    {
        be_pushint(vm, -1);
        be_return(vm);
    }
    v = control(fd, POWER_CTRL_PERCENT, 0, 0);
    close(fd);
    be_pushint(vm, (SYSERR == v) ? -1 : v);
    be_return(vm);
}

static int l_start_time_sync(bvm *vm)
{
    (void)vm;
    red_hora_iniciar();
    be_return_nil(vm);
}

static int l_millis(bvm *vm)
{
    be_pushint(vm, (int)millis());
    be_return(vm);
}

/* str() del core usa %lld, que la consola del kernel no interpreta. */
static int l_itoa(bvm *vm)
{
    char buf[32];

    snprintf(buf, sizeof(buf), "%d", (int)be_toint(vm, 1));
    be_pushstring(vm, buf);
    be_return(vm);
}

/* Simbolos LVGL reales: la fuente Montserrat los contiene. */
static int l_symbol(bvm *vm)
{
    const char *name = be_tostring(vm, 1);
    const char *s = "";

    if (strcmp(name, "wifi") == 0) s = LV_SYMBOL_WIFI;
    else if (strcmp(name, "battery_full") == 0) s = LV_SYMBOL_BATTERY_FULL;
    else if (strcmp(name, "battery_3") == 0) s = LV_SYMBOL_BATTERY_3;
    else if (strcmp(name, "battery_2") == 0) s = LV_SYMBOL_BATTERY_2;
    else if (strcmp(name, "battery_1") == 0) s = LV_SYMBOL_BATTERY_1;
    else if (strcmp(name, "battery_empty") == 0) s = LV_SYMBOL_BATTERY_EMPTY;
    else if (strcmp(name, "audio") == 0) s = LV_SYMBOL_AUDIO;
    else if (strcmp(name, "file") == 0) s = LV_SYMBOL_FILE;
    else if (strcmp(name, "settings") == 0) s = LV_SYMBOL_SETTINGS;
    else if (strcmp(name, "image") == 0) s = LV_SYMBOL_IMAGE;
    else if (strcmp(name, "play") == 0) s = LV_SYMBOL_PLAY;
    else if (strcmp(name, "pause") == 0) s = LV_SYMBOL_PAUSE;
    else if (strcmp(name, "refresh") == 0) s = LV_SYMBOL_REFRESH;
    else if (strcmp(name, "list") == 0) s = LV_SYMBOL_LIST;
    else if (strcmp(name, "power") == 0) s = LV_SYMBOL_POWER;
    else if (strcmp(name, "video") == 0) s = LV_SYMBOL_VIDEO;
    else if (strcmp(name, "edit") == 0) s = LV_SYMBOL_EDIT;
    else if (strcmp(name, "sd") == 0) s = LV_SYMBOL_SD_CARD;
    else if (strcmp(name, "home") == 0) s = LV_SYMBOL_HOME;
    else if (strcmp(name, "bell") == 0) s = LV_SYMBOL_BELL;
    else if (strcmp(name, "loop") == 0) s = LV_SYMBOL_LOOP;
    else if (strcmp(name, "close") == 0) s = LV_SYMBOL_CLOSE;
    else if (strcmp(name, "plus") == 0) s = LV_SYMBOL_PLUS;
    else if (strcmp(name, "ok") == 0) s = LV_SYMBOL_OK;
    else if (strcmp(name, "trash") == 0) s = LV_SYMBOL_TRASH;
    else if (strcmp(name, "drive") == 0) s = LV_SYMBOL_DRIVE;
    else if (strcmp(name, "keyboard") == 0) s = LV_SYMBOL_KEYBOARD;
    else if (strcmp(name, "up") == 0) s = LV_SYMBOL_UP;
    else if (strcmp(name, "down") == 0) s = LV_SYMBOL_DOWN;
    else if (strcmp(name, "left") == 0) s = LV_SYMBOL_LEFT;
    else if (strcmp(name, "right") == 0) s = LV_SYMBOL_RIGHT;

    be_pushstring(vm, s);
    be_return(vm);
}

static int l_time_text(bvm *vm)
{
    static const char *ampm[2] = { "AM", "PM" };
    char buf[24];
    uint dt = get_datetime();

    if (dt < SECS_IN_YEAR)
        strcpy(buf, "--:-- --");
    else
    {
        struct time tm;
        int h12;
        convertDate(&tm, dt);
        h12 = tm.hour % 12;
        if (0 == h12) h12 = 12;
        snprintf(buf, sizeof(buf), "%02d:%02d %s", h12, tm.minute,
                 ampm[tm.hour < 12 ? 0 : 1]);
    }
    be_pushstring(vm, buf);
    be_return(vm);
}

static int l_date_text(bvm *vm)
{
    static const char *wd[] = { "Dom", "Lun", "Mar", "Mie", "Jue", "Vie", "Sab" };
    static const char *mn[] = { "Ene", "Feb", "Mar", "Abr", "May", "Jun",
                                "Jul", "Ago", "Sep", "Oct", "Nov", "Dic" };
    char buf[32];
    uint dt = get_datetime();

    if (dt < SECS_IN_YEAR)
        strcpy(buf, "-- ---");
    else
    {
        struct time tm;
        convertDate(&tm, dt);
        snprintf(buf, sizeof(buf), "%s %d %s", wd[tm.weekday % 7],
                 tm.monthday, mn[tm.month % 12]);
    }
    be_pushstring(vm, buf);
    be_return(vm);
}

static int l_uptime_text(bvm *vm)
{
    ulong up = (ulong)clktime;
    char buf[32];

    if (up >= 86400UL)
        snprintf(buf, sizeof(buf), "%lud %02lu:%02lu", up / 86400UL,
                 (up / 3600UL) % 24UL, (up / 60UL) % 60UL);
    else
        snprintf(buf, sizeof(buf), "%lu:%02lu:%02lu", up / 3600UL,
                 (up / 60UL) % 60UL, up % 60UL);
    be_pushstring(vm, buf);
    be_return(vm);
}

/* Igual que ui_dashboard.c: lee /screen.txt (minutos, 0=nunca) y aplica
 * el timeout de backlight via LVGL_CTRL_IDLE. */
static int l_apply_screen_timeout(bvm *vm)
{
    void *f;
    char buf[16];
    int n = 0, i = 0, v = 2, dev;
    uint32 ms;

    (void)vm;
    f = fl_fopen("/screen.txt", "r");
    if (f != NULL)
    {
        n = fl_fread(buf, 1, (int)sizeof(buf) - 1, f);
        fl_fclose(f);
    }
    if (n > 0)
    {
        buf[n] = 0;
        while (buf[i] == ' ' || buf[i] == '\r' || buf[i] == '\n') i++;
        if (buf[i] >= '0' && buf[i] <= '9')
        {
            v = 0;
            while (buf[i] >= '0' && buf[i] <= '9')
            {
                v = v * 10 + (buf[i] - '0');
                i++;
            }
        }
    }
    if (v < 0) v = 2;
    if (v > 120) v = 120;
    ms = (v == 0) ? 0U : (uint32)v * 60U * 1000U;
    dev = getdev("LVGL0");
    if (!isbaddev(dev))
        control(dev, LVGL_CTRL_IDLE, (long)ms, 0);
    be_return_nil(vm);
}

void berry_data_register(bvm *vm)
{
    be_regfunc(vm, "berry_net_ip", l_net_ip);
    be_regfunc(vm, "berry_net_connected", l_net_connected);
    be_regfunc(vm, "berry_wifi_quality", l_wifi_quality);
    be_regfunc(vm, "berry_power_percent", l_power_percent);
    be_regfunc(vm, "berry_start_time_sync", l_start_time_sync);
    be_regfunc(vm, "berry_millis", l_millis);
    be_regfunc(vm, "berry_itoa", l_itoa);
    be_regfunc(vm, "berry_symbol", l_symbol);
    be_regfunc(vm, "berry_apply_screen_timeout", l_apply_screen_timeout);
    be_regfunc(vm, "berry_time_text", l_time_text);
    be_regfunc(vm, "berry_date_text", l_date_text);
    be_regfunc(vm, "berry_uptime_text", l_uptime_text);
}
