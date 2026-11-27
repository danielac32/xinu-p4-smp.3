/* =====================================================================
 * app_calculadora-cientifica.c — vista fiel a calculadora-cientifica.html.
 * Barra con DEG, pantalla de expresion/resultado, linea verde de modo
 * y teclado 5x8 con la ultima fila de ancho doble para el "0".
 * Calcula de verdad: parser con prioridades, funciones, constantes y
 * factorial.  Usa la math.h del proyecto (sin/cos/tan/sqrt/logarithm).
 * ===================================================================== */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define C_BG1    0x121B2FUL
#define C_BG2    0x0B1220UL
#define C_BAR_BD 0x2A3444UL
#define C_TEXTO  0xEAF2FFUL
#define C_MUTED  0x9FB3D1UL
#define C_VERDE  0x6EE7B7UL
#define C_NORMAL 0x202B3DUL
#define C_NORMAL_BD 0x283446UL
#define C_FN     0x1B2C43UL
#define C_FN_BD  0x24374FUL
#define C_FN_TX  0xC7D7F2UL
#define C_OP     0x3A2C28UL
#define C_OP_BD  0x5B3B2CUL
#define C_OP_TX  0xFDBA74UL
#define C_EQ     0x5584F0UL
#define C_AC     0x3A242CUL
#define C_AC_BD  0x5B3440UL
#define C_AC_TX  0xFDA4AFUL

typedef struct {
    char expr[160];
    char res[48];
    int deg, segundo;
    int listo;                 /* 1 = resultado ya calculado y visible */
    lv_obj_t *expr_l, *res_l, *modo_l, *deg_l;
} calculadora;
static calculadora *g_calc;

/* --------- utilidades de texto (snprintf de Xinu NO soporta %f/%g) --------- */

static void copiar(char *dst, size_t n, const char *src)
{
    size_t i = 0;
    if (n == 0) return;
    while (i + 1 < n && src[i]) { dst[i] = src[i]; i++; }
    dst[i] = 0;
}

static void poner(char **d, char *fin, char c)
{
    if (*d < fin) *(*d)++ = c;
}

static void poner_uint(char **d, char *fin, unsigned int v)
{
    char tmp[12];
    int n = 0;
    if (v == 0) tmp[n++] = '0';
    while (v) { tmp[n++] = (char)('0' + v % 10U); v /= 10U; }
    while (n > 0) poner(d, fin, tmp[--n]);
}

/*
 * La math.h del proyecto devuelve FLOAT_INF/FLOAT_NAN convertidos a float
 * (p.ej. 0x7f800000 -> 2139095040.0f), asi que isinf()/isnan() solos no los
 * ven.  Se comprueban tambien esos centinelas antes de mostrar nada.
 */
static int mal(float x)
{
    return isinf(x) || isnan(x) ||
           x == (float)FLOAT_INF || x == -(float)FLOAT_INF ||
           x == (float)FLOAT_NAN;
}

/* Float a decimal, sin %g: 6 cifras significativas y notacion cientifica. */
static void a_texto(char *dst, size_t n, float v)
{
    char *d = dst, *fin = dst + (n ? n - 1 : 0);
    char dig[6];
    unsigned int escala;
    int e = 0, i, last;

    if (n == 0) return;
    if (mal(v)) { copiar(dst, n, "Error"); return; }
    if (v < 0.0f) { poner(&d, fin, '-'); v = -v; }
    if (v == 0.0f) { poner(&d, fin, '0'); *d = 0; return; }

    while (v >= 10.0f && e < 38) { v /= 10.0f; e++; }
    while (v < 1.0f && e > -38) { v *= 10.0f; e--; }

    escala = (unsigned int)(v * 100000.0f + 0.5f);
    if (escala >= 1000000U) { escala = 100000U; e++; }
    for (i = 5; i >= 0; i--) { dig[i] = (char)('0' + escala % 10U); escala /= 10U; }

    last = 5;
    while (last > 0 && dig[last] == '0') last--;

    if (e >= 6 || e <= -5) {
        poner(&d, fin, dig[0]);
        if (last >= 1) {
            poner(&d, fin, '.');
            for (i = 1; i <= last; i++) poner(&d, fin, dig[i]);
        }
        poner(&d, fin, 'e');
        poner(&d, fin, e < 0 ? '-' : '+');
        poner_uint(&d, fin, e < 0 ? (unsigned int)-e : (unsigned int)e);
    } else if (e >= 0) {
        int enteros = e + 1;
        for (i = 0; i < enteros; i++) poner(&d, fin, dig[i]);
        if (enteros < 6) {
            if (last >= enteros) {
                poner(&d, fin, '.');
                for (i = enteros; i <= last; i++) poner(&d, fin, dig[i]);
            }
        } else {
            for (i = 6; i <= e; i++) poner(&d, fin, '0');
        }
    } else {
        poner(&d, fin, '0');
        poner(&d, fin, '.');
        for (i = 0; i < -e - 1; i++) poner(&d, fin, '0');
        for (i = 0; i <= last; i++) poner(&d, fin, dig[i]);
    }
    *d = 0;
}

/* --------- parser recursivo --------- */
typedef struct { const char *p; int err; } lector;

static void saltar(lector *q) { while (*q->p == ' ') q->p++; }

static float valor(lector *q);

/* Marca el error cuando la libreria devuelve un infinito/NaN centinela. */
static float valida(lector *q, float x)
{
    if (mal(x)) q->err = 1;
    return x;
}

static float primario(lector *q)
{
    saltar(q);
    char ch = *q->p;
    if (ch == '(') {
        q->p++;
        float v = valor(q);
        saltar(q);
        if (*q->p == ')') q->p++;
        else q->err = 1;
        return v;
    }
    if (ch == '-' || ch == '+') {
        q->p++;
        float v = primario(q);
        return (ch == '-') ? -v : v;
    }
    if (ch >= '0' && ch <= '9') {
        float v = 0;
        while (*q->p >= '0' && *q->p <= '9') { v = v * 10 + (*q->p - '0'); q->p++; }
        if (*q->p == '.') {
            float mult = 0.1f;
            q->p++;
            while (*q->p >= '0' && *q->p <= '9') {
                v += (*q->p - '0') * mult;
                mult *= 0.1f;
                q->p++;
            }
        }
        return v;
    }
    if (ch == 'p' && q->p[1] == 'i' && q->p[2] != '(') { q->p += 2; return FLOAT_PI; }
    if (ch == 'e' && q->p[1] != '(') { q->p++; return 2.71828183f; }

    /* Funcion explicita en la expresion: sin/cos/tan directas, asin/... inversas.
     * El modo 2nd solo cambia lo que se ESCRIBE, no el significado de lo ya escrito. */
    static const char *fn[] = {"asin", "acos", "atan", "sqrt", "sin",
                               "cos", "tan", "log", "ln", NULL};
    for (int i = 0; fn[i]; i++) {
        int n = (int)strlen(fn[i]);
        if (strncmp(q->p, fn[i], n) == 0) {
            q->p += n;
            saltar(q);
            float x = primario(q);       /* acepta sin(30) y sin 30 */
            if (strcmp(fn[i], "sin") == 0)
                x = sin(x * (g_calc->deg ? DEG_TO_RAD : 1.0f));
            else if (strcmp(fn[i], "cos") == 0)
                x = cos(x * (g_calc->deg ? DEG_TO_RAD : 1.0f));
            else if (strcmp(fn[i], "tan") == 0)
                x = tan(x * (g_calc->deg ? DEG_TO_RAD : 1.0f));
            else if (strcmp(fn[i], "sqrt") == 0) x = sqrt(x);
            else if (strcmp(fn[i], "log") == 0)  x = logarithm(x, 1);
            else if (strcmp(fn[i], "ln") == 0)   x = logarithm(x, 0);
            else if (strcmp(fn[i], "asin") == 0) {
                x = asin(x);
                if (g_calc->deg) x *= 180.0f / FLOAT_PI;
            }
            else if (strcmp(fn[i], "acos") == 0) {
                x = acos(x);
                if (g_calc->deg) x *= 180.0f / FLOAT_PI;
            }
            else if (strcmp(fn[i], "atan") == 0) {
                x = atan(x);
                if (g_calc->deg) x *= 180.0f / FLOAT_PI;
            }
            return valida(q, x);
        }
    }
    q->err = 1;
    return 0;
}

static float factorial(float x)
{
    if (x < 0 || x > 20) return uint_to_float(FLOAT_INF);
    float r = 1;
    for (int i = 2; i <= (int)x; i++) r *= i;
    return r;
}

static float potencia(lector *q)
{
    float base = primario(q);
    saltar(q);
    if (*q->p == '!') { q->p++; base = factorial(base); saltar(q); }
    if (*q->p == '%') { q->p++; base /= 100.0f; }
    if (*q->p == '^') {
        q->p++;
        float e = potencia(q);           /* asociativa a la derecha */
        return valida(q, powf(base, e));
    }
    return valida(q, base);
}

static float termino(lector *q)
{
    float v = potencia(q);
    for (;;) {
        saltar(q);
        char op = *q->p;
        if (op != '*' && op != '/') return v;   /* '%' ya es postfijo en potencia() */
        q->p++;
        float d = potencia(q);
        if (op == '*') v *= d;
        else { if (d == 0) { q->err = 1; return 0; } v /= d; }
    }
}

static float valor(lector *q)
{
    float v = termino(q);
    for (;;) {
        saltar(q);
        char op = *q->p;
        if (op != '+' && op != '-') return v;
        q->p++;
        float d = termino(q);
        v = (op == '+') ? v + d : v - d;
    }
}

/* Solo se llama al pulsar '=' (o al cambiar DEG/RAD despues de '='). */
static void calcular(calculadora *s)
{
    lector q = { s->expr, 0 };
    float r = valor(&q);
    saltar(&q);
    if (q.err || *q.p || mal(r)) copiar(s->res, sizeof s->res, "Error");
    else a_texto(s->res, sizeof s->res, r);
    s->listo = 1;
}

/* Pinta sin recalcular: mientras se escribe no se muestra ningun parcial. */
static void actualizar(calculadora *s)
{
    lv_label_set_text(s->expr_l, s->expr);
    lv_label_set_text(s->deg_l, s->deg ? "DEG" : "RAD");
    char b[96];
    /*snprintf(b, sizeof b, "Modo: Cientifica - %s - Historial disponible",
             s->segundo ? "2nd" : "1st");
    lv_label_set_text(s->modo_l, b);*/
    if (!s->listo) copiar(s->res, sizeof s->res, "0");
    lv_label_set_text(s->res_l, s->res);
}

static int es_operador(const char *k)
{
    return !strcmp(k, "+") || !strcmp(k, "-") || !strcmp(k, "*") ||
           !strcmp(k, "/") || !strcmp(k, "^") || !strcmp(k, "%") ||
           !strcmp(k, "!");
}

static int es_funcion(const char *k)
{
    size_t n = strlen(k);
    return n > 1 && k[n - 1] == '(';
}

static void anadir(calculadora *s, const char *txt)
{
    if (s->listo) {
        /* Tras '=' se empieza una entrada nueva, salvo que se encadene el
         * resultado con un operador o se le aplique una funcion. */
        s->listo = 0;
        if (strcmp(s->res, "Error") != 0) {
            if (es_operador(txt)) {
                copiar(s->expr, sizeof s->expr, s->res);
            } else if (es_funcion(txt)) {
                char tmp[160];
                snprintf(tmp, sizeof tmp, "%s%s)", txt, s->res);
                copiar(s->expr, sizeof s->expr, tmp);
                actualizar(s);
                return;
            } else {
                s->expr[0] = 0;
            }
        } else {
            s->expr[0] = 0;
        }
    }
    size_t usa = strlen(s->expr), libre = sizeof(s->expr) - usa - 1;
    size_t add = strlen(txt);
    if (add >= libre) return;
    memcpy(s->expr + usa, txt, add + 1);
    actualizar(s);
}

static void tecla(lv_event_t *e)
{
    calculadora *s = g_calc;
    if (!s) return;
    const char *k = (const char *)lv_event_get_user_data(e);
    if (!k) return;

    if (!strcmp(k, "AC")) {
        s->expr[0] = 0;
        copiar(s->res, sizeof s->res, "0");
        s->listo = 0;
        actualizar(s);
        return;
    }
    if (!strcmp(k, "=")) {
        calcular(s);
        actualizar(s);
        return;
    }
    if (!strcmp(k, "2nd")) {
        s->segundo = !s->segundo;
        if (s->listo) calcular(s);
        actualizar(s);
        return;
    }
    if (!strcmp(k, "deg")) {
        s->deg = !s->deg;
        if (s->listo) calcular(s);  /* el mismo expr puede cambiar con DEG/RAD */
        actualizar(s);
        return;
    }
    if (!strcmp(k, "1/x")) {
        char viejo[160];
        if (s->listo && strcmp(s->res, "Error") != 0)
            copiar(s->expr, sizeof s->expr, s->res);
        s->listo = 0;
        copiar(viejo, sizeof viejo, s->expr);
        snprintf(s->expr, sizeof s->expr, "1/(%s)", viejo);
        actualizar(s);
        return;
    }
    if (!strcmp(k, "sin") && s->segundo) { anadir(s, "asin("); return; }
    if (!strcmp(k, "cos") && s->segundo) { anadir(s, "acos("); return; }
    if (!strcmp(k, "tan") && s->segundo) { anadir(s, "atan("); return; }
    anadir(s, k);
}

static void limpio(lv_obj_t *o)
{
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_outline_width(o, 0, 0);
    lv_obj_set_style_shadow_width(o, 0, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(o, LV_OBJ_FLAG_EVENT_BUBBLE);
}

static lv_obj_t *lbl(lv_obj_t *p, int x, int y, const char *t,
                     uint32_t c, const lv_font_t *f)
{
    lv_obj_t *l = lv_label_create(p);
    lv_obj_set_pos(l, x, y);
    lv_label_set_text(l, t);
    lv_obj_set_style_text_font(l, f ? f : &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(c), 0);
    lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
    return l;
}

static lv_obj_t *caja(lv_obj_t *v, int x, int y, int w, int h,
                      const char *txt, uint32_t bg, uint32_t bd,
                      uint32_t fg, const lv_font_t *f)
{
    lv_obj_t *b = lv_obj_create(v);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    limpio(b);
    lv_obj_set_style_radius(b, 12, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(bg), 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(bd), 0);
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(fg), 0);
    lv_obj_center(l);
    lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
    return b;
}

lv_obj_t *app_calculadora_cientifica(lv_obj_t *parent)
{
    calculadora *s = (calculadora *)malloc(sizeof(calculadora));
    if (!s) return NULL;
    memset(s, 0, sizeof(*s));
    g_calc = s;
    s->deg = 1;
    s->listo = 0;
    copiar(s->res, sizeof s->res, "0");
    snprintf(s->expr, sizeof s->expr, "sin(30) + sqrt(144) * 2");

    lv_obj_t *v = lv_obj_create(parent);
    lv_obj_set_size(v, 320, 480);
    limpio(v);
    lv_obj_set_style_bg_color(v, lv_color_hex(C_BG1), 0);
    lv_obj_set_style_bg_grad_color(v, lv_color_hex(C_BG2), 0);
    lv_obj_set_style_bg_grad_dir(v, LV_GRAD_DIR_VER, 0);

    lv_obj_t *bar = lv_obj_create(v);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_size(bar, 320, 34);
    limpio(bar);
    lv_obj_set_style_bg_color(bar, lv_color_hex(C_BG2), 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(C_BAR_BD), 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lbl(bar, 10, 10, "Calculadora cientifica", C_TEXTO, NULL);
    s->deg_l = lbl(bar, 286, 10, "DEG", C_MUTED, &lv_font_unscii_8);

    /* pantalla: expresion y resultado alineados a la derecha */
    s->expr_l = lbl(v, 14, 44, "", C_MUTED, &lv_font_montserrat_14);
    lv_obj_set_width(s->expr_l, 292);
    lv_obj_set_style_text_align(s->expr_l, LV_TEXT_ALIGN_RIGHT, 0);
    s->res_l = lbl(v, 14, 68, "0", C_TEXTO, &lv_font_montserrat_26);
    lv_obj_set_width(s->res_l, 292);
    lv_obj_set_style_text_align(s->res_l, LV_TEXT_ALIGN_RIGHT, 0);

    s->modo_l = lbl(v, 14, 112, "", C_VERDE, &lv_font_unscii_8);

    /* teclado 5 columnas x 7 filas; el 0 ocupa dos columnas */
    static const char *txt[] = {
        "2nd", "deg", "sin", "cos", "tan",
        "x2",  "sqrt", "xY",  "log", "ln",
        "(",   ")",    "pi",  "e",   "AC",
        "7",   "8",    "9",   "/",   "%",
        "4",   "5",    "6",   "*",   "1/x",
        "1",   "2",    "3",   "-",   "!",
        "0",   "0",    ".",   "+",   "="
    };
    static const char *val[] = {
        "2nd", "deg", "sin", "cos", "tan",
        "^2",  "sqrt(", "^",  "log(", "ln(",
        "(",   ")",    "pi",  "e",   "AC",
        "7",   "8",    "9",   "/",   "%",
        "4",   "5",    "6",   "*",   "1/x",
        "1",   "2",    "3",   "-",   "!",
        "0",   "0",    ".",   "+",   "="
    };
    for (int i = 0; i < 35; i++) {
        int r = i / 5, c = i % 5;
        int w = (i == 30 || i == 31) ? 0 : 56;   /* 0 = ancho doble */
        int x = 8 + c * 62;
        if (i == 31) continue;                    /* lo dibuja la ficha 30 */
        if (i == 30) w = 118;
        uint32_t bg = C_NORMAL, bd = C_NORMAL_BD, fg = C_TEXTO;
        if (r < 3) { bg = C_FN; bd = C_FN_BD; fg = C_FN_TX; }
        if (!strcmp(val[i], "/") || !strcmp(val[i], "*") ||
            !strcmp(val[i], "-") || !strcmp(val[i], "+")) {
            bg = C_OP; bd = C_OP_BD; fg = C_OP_TX;
        }
        if (!strcmp(val[i], "AC")) { bg = C_AC; bd = C_AC_BD; fg = C_AC_TX; }
        if (!strcmp(val[i], "="))  { bg = C_EQ; bd = C_EQ; fg = 0xFFFFFFUL; }
        lv_obj_t *b = caja(v, x, 130 + r * 50, w, 44, txt[i], bg, bd, fg,
                           &lv_font_montserrat_14);
        lv_obj_add_event_cb(b, tecla, LV_EVENT_CLICKED, (void *)val[i]);
    }

    actualizar(s);
    return v;
}
