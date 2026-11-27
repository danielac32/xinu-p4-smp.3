/**
 * @file setjmp.h
 *
 * setjmp/longjmp minimo para el core de Berry (exception handling).
 * RISC-V RV32 con ABI ilp32f: se salvan ra, sp, s0-s11 y fs0-fs11 + fcsr.
 */
#ifndef _SETJMP_H_
#define _SETJMP_H_

typedef unsigned long jmp_buf[32];

#ifdef __cplusplus
extern "C" {
#endif

int setjmp(jmp_buf env);
void longjmp(jmp_buf env, int value) __attribute__((noreturn));

#ifdef __cplusplus
}
#endif

#endif
