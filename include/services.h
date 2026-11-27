#ifndef _SERVICES_H_
#define _SERVICES_H_

#include <kernel.h>
#include <thread.h>

#define SVC_MAX     20
#define SVC_NOMBRE 20
#define SVC_RUTA   64

/* Tipo de entrada del registro:
 *   SVC_TAREA       hebra normal, create_on + ready y se sigue
 *   SVC_TAREA_BLOQ  hebra que el lanzador espera (boot, netready)
 *   SVC_SERVICIO    funcion que arranca su propio daemon y vuelve
 *   SVC_TAREA_BC    hebra que ejecuta un .bc de la microSD (vmAppTask)
 */
enum { SVC_TAREA = 0, SVC_TAREA_BLOQ = 1, SVC_SERVICIO = 2, SVC_TAREA_BC = 3 };

void svc_init(void);
int svc_register(const char *nombre, int (*fn)(void), uint stack,
                 int tipo, uint8 core);
/* Registra un bytecode como tarea: fn recibe la ruta como primer argumento. */
int svc_register_bc(const char *nombre, int (*fn)(void), const char *ruta,
                    uint stack, uint8 core);
int svc_start(const char *nombre);
int svc_wait(const char *nombre);
int svc_stop(const char *nombre);
int svc_status(const char *nombre);
void svc_list(void);

#endif
