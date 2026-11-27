/* =====================================================================
 * red_hora.h — hora real desde internet para el dashboard.
 *
 * La tarea de red nunca toca LVGL: solo ajusta el reloj del sistema
 * (set_datetime) y deja que la UI lea get_datetime().
 * ===================================================================== */
#ifndef RED_HORA_H
#define RED_HORA_H

/* Arranca la primera sincronizacion (no bloquea). */
void red_hora_iniciar(void);

/* Llamar periodicamente desde un timer de LVGL: reintenta si aun no hay
 * red y resincroniza cada 30 minutos. */
void red_hora_poll(void);

/* 1 si ya se obtuvo la hora de la red al menos una vez. */
int red_hora_ok(void);

#endif
