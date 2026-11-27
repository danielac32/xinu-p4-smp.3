/* xsh_shot.c - volcar la pantalla LVGL a /shot.bmp */
#include <stdio.h>
#include <shell.h>
#include <lvgl.h>

shellcmd xsh_shot(int nargs, char *args[])
{
    (void)nargs; (void)args;
    if (lvglShotBmp("/shot.bmp") != OK)
    {
        fprintf(stderr, "shot: no se pudo volcar\r\n");
        return SHELL_ERROR;
    }
    printf("shot: /shot.bmp\r\n");
    return SHELL_OK;
}
