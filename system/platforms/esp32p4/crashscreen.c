/**
 * @file crashscreen.c
 *
 * Pantalla de fallo del kernel (estilo "pantalla azul") dibujada
 * directamente sobre el LCD cuando ocurre una excepción no manejada.
 * No usa LVGL (el estado puede estar corrupto) y dibuja con las primitivas
 * del panel (device/lcd-esp32p4). Tras mostrar la información reinicia
 * el SoC automaticamente; el toque solo lo acelera.  No hay boton que
 * obligue al usuario a interactuar.
 */
/* Embedded Xinu, ESP32-P4. */

#include <kernel.h>
#include <stddef.h>
#include <stdint.h>
#include <riscv.h>
#include <trap.h>
#include <device.h>
#include <lcd.h>
#include <touch.h>
#include <power.h>

/* Primitivas directas del panel (device/lcd-esp32p4/st7796.c). */
extern void lcdPanelFill(uint16_t color);
extern void lcdPanelFillRect(int x, int y, int w, int h, uint16_t color);
extern void lcdPanelText(const char *s, int x, int y, uint16_t fg, uint16_t bg);
extern void lcdPanelBacklight(bool on);

/* Reloj de bits SPI del panel (lcdSpi.c), por si hiciera falta asegurar. */
extern uint32_t lcdSpiClockHz(void);

/* Colores (RGB565). Azul tipo BSOD moderno y blanco. */
#define CRASH_BG     0x03DA  /* aprox. (0,120,215) */
#define CRASH_FG     0xFFFF  /* blanco */
#define CRASH_BTN    0xFFFF  /* borde/relleno botón */
#define CRASH_BTNFG  0x03DA  /* texto botón */

static void hex32(char *out, uint32_t v)
{
    static const char h[] = "0123456789ABCDEF";
    int i;

    out[0] = '0';
    out[1] = 'x';
    for (i = 0; i < 8; i++)
    {
        out[2 + i] = h[(v >> ((7 - i) * 4)) & 0xF];
    }
    out[10] = '\0';
}

static void line_pair(int y, const char *label, uint32_t v, uint16_t fg, uint16_t bg)
{
    char buf[11];

    lcdPanelText(label, 16, y, fg, bg);
    hex32(buf, v);
    lcdPanelText(buf, 152, y, fg, bg);
}

static const char *cause_name(uint32_t cause)
{
    switch (cause)
    {
    case 0:  return "Inst. desalineada";
    case 1:  return "Fallo acceso inst.";
    case 2:  return "Inst. ilegal";
    case 3:  return "Breakpoint";
    case 4:  return "Carga desalineada";
    case 5:  return "Fallo acceso carga";
    case 6:  return "Store desalineado";
    case 7:  return "Fallo acceso store";
    case 8:  return "ecall U";
    case 9:  return "ecall S";
    case 11: return "ecall M";
    case 12: return "Fallo pag. inst.";
    case 13: return "Fallo pag. carga";
    case 15: return "Fallo pag. store";
    default: return "Desconocida";
    }
}

static void do_reset(void)
{
    volatile uint32_t *reg = (volatile uint32_t *)0x50111014UL;
    volatile uint32_t spin;

    /* Primero el PMIC: los bits de reset de coreno siempre reinician el
     * SoC completo si el trap ocurre en el otro core.  AXP2101 0x10[1]
     * hace un soft reset real de la placa. */
    (void)power_reset();

    /* Si el PMIC no responde, ultimo recurso: ambos cores. */
    *reg = (1UL << 13) | (1UL << 29);
    for (spin = 0; spin < 4000000UL; spin++)
    {
        asm volatile("nop");
    }
    for (;;)
    {
        asm volatile("nop");
    }
}

static void delay_crash(volatile uint32_t loops)
{
    while (loops--)
    {
        asm volatile("nop");
    }
}

/* mtime del CLINT, no el CSR `cycle`: en el trap conviene evitar CSRs
 * opcionales y usar la misma fuente que el scheduler.  1.8e9 ticks son
 * ~5 s a 360 MHz. */
extern uint64_t mtime64_public(void);
#define CRASH_REBOOT_TICKS 180000000ULL
#define CRASH_REBOOT_GUARD 0x7FFFFFFFUL

/**
 * Muestra la pantalla de fallo y espera el reinicio.
 * No retorna. Pensada para llamarse con interrupciones deshabilitadas.
 */
void crash_screen(uint32_t cause, trap_frame_t *frame) __attribute__((noreturn));
void crash_screen(uint32_t cause, trap_frame_t *frame)
{
    uint32_t mtval = (uint32_t)read_csr(mtval);
    uint32_t mepc  = frame ? frame->mepc : (uint32_t)read_csr(mepc);
    char h[11];
    int y;

    /* Mejor esfuerzo: encender backlight y pintar sin pasar por LVGL/locks. */
    lcdPanelBacklight(true);
    lcdPanelFill(CRASH_BG);

    lcdPanelText(":(", 16, 24, CRASH_FG, CRASH_BG);
    lcdPanelText("XINU tuvo un problema", 16, 56, CRASH_FG, CRASH_BG);
    lcdPanelText("y necesita reiniciarse.", 16, 72, CRASH_FG, CRASH_BG);

    y = 112;
    lcdPanelText("Causa (mcause):", 16, y, CRASH_FG, CRASH_BG);
    hex32(h, cause);
    lcdPanelText(h, 152, y, CRASH_FG, CRASH_BG);
    lcdPanelText(cause_name(cause), 16, y + 16, CRASH_FG, CRASH_BG);

    y = 160;
    line_pair(y,      "PC (mepc):",   mepc,               CRASH_FG, CRASH_BG);
    line_pair(y + 16, "mtval:",       mtval,              CRASH_FG, CRASH_BG);
    if (frame)
    {
        line_pair(y + 32, "ra:",        frame->ra,          CRASH_FG, CRASH_BG);
        line_pair(y + 48, "a0:",        frame->a0,          CRASH_FG, CRASH_BG);
        line_pair(y + 64, "a1:",        frame->a1,          CRASH_FG, CRASH_BG);
        line_pair(y + 80, "a2:",        frame->a2,          CRASH_FG, CRASH_BG);
        line_pair(y + 96, "a3:",        frame->a3,          CRASH_FG, CRASH_BG);
        line_pair(y + 112,"a4:",        frame->a4,          CRASH_FG, CRASH_BG);
        line_pair(y + 128,"a5:",        frame->a5,          CRASH_FG, CRASH_BG);
        line_pair(y + 144,"a6:",        frame->a6,          CRASH_FG, CRASH_BG);
        line_pair(y + 160,"a7:",        frame->a7,          CRASH_FG, CRASH_BG);
        line_pair(y + 176,"mstatus:",   frame->mstatus,     CRASH_FG, CRASH_BG);
    }

    lcdPanelText("Reinicio automatico en unos segundos.", 16, 380,
                 CRASH_FG, CRASH_BG);
    lcdPanelText("No hace falta tocar la pantalla.", 16, 396,
                 CRASH_FG, CRASH_BG);

    /* Reinicio automatico: el trap no puede depender de que alguien
     * toque la pantalla.  El toque sigue acelerando el reinicio. */
    {
        uint64_t start = mtime64_public();
        uint32_t guard = CRASH_REBOOT_GUARD;

        for (;;)
        {
            touch_point_t pt;
            int n;

            n = control(TOUCH0, TOUCH_CTRL_READ, (long)&pt, 1);
            if (n > 0)
            {
                delay_crash(200000); /* pequeno debounce */
                do_reset();
            }

            if (mtime64_public() - start >= CRASH_REBOOT_TICKS ||
                guard-- == 0)
            {
                do_reset();
            }
            delay_crash(50000);
        }
    }
}
