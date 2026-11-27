/* setjmp.S — soporte minimo de excepciones para Berry en RV32/ilp32f.
 *
 * jmp_buf (include/setjmp.h):
 *   0 ra, 4 sp, 8..52 s0..s11, 56..100 fs0..fs11, 104 fcsr.
 * Se salvan solo registros callee-saved; los temporales no sobreviven a
 * la llamada que hizo longjmp y no deben hacerlo.
 */

    .globl setjmp
    .type setjmp, @function
setjmp:
    sw      ra, 0(a0)
    sw      sp, 4(a0)
    sw      s0, 8(a0)
    sw      s1, 12(a0)
    sw      s2, 16(a0)
    sw      s3, 20(a0)
    sw      s4, 24(a0)
    sw      s5, 28(a0)
    sw      s6, 32(a0)
    sw      s7, 36(a0)
    sw      s8, 40(a0)
    sw      s9, 44(a0)
    sw      s10, 48(a0)
    sw      s11, 52(a0)
    fsw     fs0, 56(a0)
    fsw     fs1, 60(a0)
    fsw     fs2, 64(a0)
    fsw     fs3, 68(a0)
    fsw     fs4, 72(a0)
    fsw     fs5, 76(a0)
    fsw     fs6, 80(a0)
    fsw     fs7, 84(a0)
    fsw     fs8, 88(a0)
    fsw     fs9, 92(a0)
    fsw     fs10, 96(a0)
    fsw     fs11, 100(a0)
    frcsr   t0
    sw      t0, 104(a0)
    li      a0, 0
    ret
    .size setjmp, .-setjmp

    .globl longjmp
    .type longjmp, @function
longjmp:
    lw      ra, 0(a0)
    lw      sp, 4(a0)
    lw      s0, 8(a0)
    lw      s1, 12(a0)
    lw      s2, 16(a0)
    lw      s3, 20(a0)
    lw      s4, 24(a0)
    lw      s5, 28(a0)
    lw      s6, 32(a0)
    lw      s7, 36(a0)
    lw      s8, 40(a0)
    lw      s9, 44(a0)
    lw      s10, 48(a0)
    lw      s11, 52(a0)
    flw     fs0, 56(a0)
    flw     fs1, 60(a0)
    flw     fs2, 64(a0)
    flw     fs3, 68(a0)
    flw     fs4, 72(a0)
    flw     fs5, 76(a0)
    flw     fs6, 80(a0)
    flw     fs7, 84(a0)
    flw     fs8, 88(a0)
    flw     fs9, 92(a0)
    flw     fs10, 96(a0)
    flw     fs11, 100(a0)
    lw      t0, 104(a0)
    fscsr   t0
    mv      a0, a1
    bnez    a0, 1f
    li      a0, 1
1:
    ret
    .size longjmp, .-longjmp
