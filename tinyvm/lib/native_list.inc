/* =====================================================================
 * FUENTE UNICA de las llamadas del sistema (nativas del lenguaje).
 * Cada linea describe UNA llamada con su nombre y aridad (min, max).
 *
 * Para AGREGAR una nueva llamada "foo(a, b)":
 *   1) Anade la linea a la seccion correspondiente:
 *        NATIVE_N(foo, 2, 2)
 *      - En NATIVES_CORE: autonoma (la implementa vm/vm.c).
 *      - En NATIVES_HARDWARE: de hardware/demo (la implementa vm/main_vm.c).
 *   2) Escribe la funcion C del callback con sufijo _internal (CORE)
 *      o hf_ (HARDWARE) en el archivo correspondiente.
 *
 * Esta archivo NO se compila solo: lo incluyen natives.c, vm.c y main_vm.c
 * redefiniendo la macro NATIVE_N para generar cada tabla.
 * ===================================================================== */

#ifdef NATIVES_CORE
/* ===== Llamadas autonomas del sistema (siempre disponibles) ===== */
/* argumentos de script */
NATIVE_N(argc, 0, 0)
NATIVE_N(arg,  1, 1)
NATIVE_N(argv, 0, 0)

/* conversion de tipos */
NATIVE_N(atoi, 1, 1)
NATIVE_N(str,  1, 1)
NATIVE_N(hex,  1, 1)

/* aritmetica y utilidades */
NATIVE_N(sum,  2, 2)
NATIVE_N(abs,  1, 1)

/* tiempo y utilidades */
NATIVE_N(millis, 0, 0)
NATIVE_N(random, 2, 2)
NATIVE_N(random_seed, 1, 1)
#endif /* NATIVES_CORE */

#ifdef NATIVES_HARDWARE
/* ===== Llamadas de hardware / demo (las registra vm/main_vm.c) ===== */
NATIVE_N(blink,      2, 2)
NATIVE_N(gpio_write, 2, 2)
NATIVE_N(delay,      1, 1)
NATIVE_N(adc_read,   1, 1)
NATIVE_N(read_file,  1, 1)
NATIVE_N(print_str,  1, 1)
NATIVE_N(temp_pin,   1, 1)

/* ===== Registro generico del kernel =====
 * La VM no sabe que hay detras de cada nombre: solo pide al registro
 * (system/services.c) que arranque, espere, pare o consulte una entrada.
 */
NATIVE_N(start,  1, 1)   /* start("sshd")  */
NATIVE_N(wait,   1, 1)   /* wait("netboot") */
NATIVE_N(stop,   1, 1)   /* stop("sshd")   */
NATIVE_N(status, 1, 1)   /* status("sshd") */
NATIVE_N(list,   0, 0)   /* list()         */

/* Tiempo generico: duerme al llamador sin conocer red, WiFi ni procesos. */
NATIVE_N(sleep,  1, 1)   /* sleep(ms)      */
#endif /* NATIVES_HARDWARE */
