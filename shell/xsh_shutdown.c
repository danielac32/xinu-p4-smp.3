/**
 * @file     xsh_shutdown.c
 *
 * Shell command (shutdown): apaga la placa por software mediante el PMIC
 * AXP2101.  El bit 0 del registro 0x10 (SOFT_PWROFF) corta las railes
 * principales; el SoC pierde alimentacion y no vuelve hasta que se pulse
 * el boton de encendido o se reconecte VBUS.
 */
/* Embedded Xinu, Copyright (C) 2026.  All rights reserved. */

#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <kernel.h>
#include <device.h>
#include <power.h>

/**
 * @ingroup shell
 *
 * Shell command (shutdown).
 * @param nargs number of arguments in args array
 * @param args  array of arguments
 * @return non-zero value on error
 */
shellcmd xsh_shutdown(int nargs, char *args[])
{
    int powerfd;

    if (nargs == 2 && strcmp(args[1], "--help") == 0)
    {
        printf("Usage: %s\n\n", args[0]);
        printf("Description:\n");
        printf("\tPowers off the board through the AXP2101 PMIC.\n");
        printf("Options:\n");
        printf("\t--help\tdisplay this help and exit\n");
        return OK;
    }

    if (nargs > 1)
    {
        fprintf(stderr, "%s: too many arguments\n", args[0]);
        fprintf(stderr, "Try '%s --help' for more information\n", args[0]);
        return SYSERR;
    }

    powerfd = getdev("/dev/power0");
    if (SYSERR == powerfd)
    {
        fprintf(stderr, "%s: /dev/power0 is not mounted\n", args[0]);
        return SYSERR;
    }

    printf("shutdown: apagando el AXP2101...\n");

    if (OK != control(powerfd, POWER_CTRL_SHUTDOWN, 0, 0))
    {
        close(powerfd);
        fprintf(stderr, "%s: el PMIC no acepto el apagado\n", args[0]);
        return SYSERR;
    }

    /* Si el PMIC no corta la rail (por ejemplo con VBUS conectado), al menos
     * no dejamos el device abierto. */
    close(powerfd);
    fprintf(stderr, "%s: el PMIC sigue encendido\n", args[0]);
    return SYSERR;
}
