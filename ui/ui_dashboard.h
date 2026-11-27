/**
 * @file ui_dashboard.h
 *
 * Dashboard UI 320x480 (convertido de dashboard.html a LVGL 8).
 * Vive en la carpeta ui/ y se lanza como tarea desde system/main.c,
 * igual que se lanzaba el launcher.
 */
#ifndef _UI_DASHBOARD_H_
#define _UI_DASHBOARD_H_

/* Tarea que crea el dashboard y se queda vivo atendiendo los eventos
 * (swipe entre paginas, dots del footer, drawer de widgets y botones
 * que lanzan los ELFs de las apps).  Corre en la hebra que la crea. */
thread ui_dashboard_task(void);

#endif /* _UI_DASHBOARD_H_ */
