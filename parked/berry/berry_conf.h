/* berry_conf.h — configuracion de Berry para Xinu ESP32-P4.
 *
 * El core de Berry se compila tal cual; este archiva sustituye los servicios
 * de libc por los del kernel (PSRAM, FAT, consola).  No se activan modulos
 * que dependan de sistema operativo: las apps usan los natives lv_* que
 * registra berry/berry_lvgl.c.
 */
#ifndef BERRY_CONF_XINU_H
#define BERRY_CONF_XINU_H

#include <stdint.h>
#include <assert.h>                 /* be_module.c usa assert() directamente */
#include <memory.h>                 /* psram_malloc/free/realloc */

#define BE_DEBUG                        0
#define BE_INTGER_TYPE                  2       /* int de 32 bits */
#define BE_USE_SINGLE_FLOAT             0
#define BE_BYTES_MAX_SIZE               (32 * 1024)

#define BE_USE_PRECOMPILED_OBJECT       1
#define BE_USE_FILE_SYSTEM              1
#define BE_USE_SCRIPT_COMPILER          0       /* solo bytecode .bec */
#define BE_USE_BYTECODE_SAVER           0
#define BE_USE_BYTECODE_LOADER          1
#define BE_USE_SHARED_LIB               0
#define BE_USE_OVERLOAD_HASH            0
#define BE_USE_DEBUG_HOOK               0
#define BE_USE_DEBUG_GC                 0
#define BE_USE_DEBUG_STACK              0
#define BE_USE_MEM_ALIGNED              0

#define BE_STACK_TOTAL_MAX              20000
#define BE_STACK_FREE_MIN               10
#define BE_STACK_START                  50
#define BE_CONST_SEARCH_SIZE            50
#define BE_USE_STR_HASH_CACHE           0

/* Modulos: solo string.  El resto depende de libc/OS y no se usa. */
#define BE_USE_STRING_MODULE            1
#define BE_USE_JSON_MODULE              0
#define BE_USE_MATH_MODULE              0
#define BE_USE_TIME_MODULE              0
#define BE_USE_OS_MODULE                0
#define BE_USE_GLOBAL_MODULE            1
#define BE_USE_SYS_MODULE               0
#define BE_USE_DEBUG_MODULE             0
#define BE_USE_GC_MODULE                0
#define BE_USE_SOLIDIFY_MODULE          0
#define BE_USE_INTROSPECT_MODULE        0
#define BE_USE_STRICT_MODULE            0

/* Las sustituciones de abort/exit las implementa default/be_port.c. */
void berry_abort(void);
void berry_exit(int code);
double fmod(double x, double y);   /* MOD con reales; no hay libm completa */

/* El heap de Berry vive en PSRAM, no en el L2MEM del kernel. */
#define BE_EXPLICIT_MALLOC              psram_malloc
#define BE_EXPLICIT_FREE                psram_free
#define BE_EXPLICIT_REALLOC             psram_realloc
#define BE_EXPLICIT_ABORT               berry_abort
#define BE_EXPLICIT_EXIT                berry_exit

#define be_assert(expr)                 ((void)0)

#endif
