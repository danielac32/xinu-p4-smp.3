/* =====================================================================
 * app_gestor-archivos.c — gestor de archivos (logica tipo xsh_ls).
 *
 * Lista el contenido real de la FAT (fl_opendir/fl_readdir), muestra
 * detalles (nombre, tipo/tamano) y permite navegar por directorios.
 * No abre ni previsualiza archivos.
 *
 * Controles:
 *   - Atras: sube al directorio padre.
 *   - Eliminar: borra el elemento seleccionado.
 *       Archivo: requiere confirmar pulsando Eliminar otra vez.
 *       Carpeta: intenta borrado vacio; si no esta vacia, Eliminar
 *                otra vez realiza borrado recursivo (fs_remove_tree).
 *   - Lista con scroll vertical.
 *
 * Seleccion: toque en archivo lo selecciona; toque en carpeta la abre.
 * Pulsacion larga en carpeta la selecciona (para poder borrarla).
 *
 * La FAT ya esta montada por el kernel; no se llama a fl_init ni a
 * fl_attach_media.
 * ===================================================================== */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <memory.h>
#include "lvgl/lvgl.h"
#include "fat_filelib.h"
#include "fsutil.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define BG_TOP    0x121B2FUL
#define BG_BOT    0x0B1220UL
#define TEXTO     0xEAF2FFUL
#define MUTED     0x9FB3D1UL
#define AZUL      0x4DA3FFUL
#define LINEA     0x1B2638UL
#define FILA_BG   0x162238UL
#define SEL_BG    0x243349UL
#define ROJO      0xF87171UL
#define AMAR      0xFBBF24UL

#define RUTA_MAX    128
#define NOMBRE_MAX  (FATFS_MAX_LONG_FILENAME + 8)
#define MAX_ITEMS   128

#define PEND_NONE   0
#define PEND_FILE   1   /* confirmar borrar archivo */
#define PEND_DIR    2   /* confirmar borrar carpeta vacia */
#define PEND_TREE   3   /* confirmar borrado recursivo */

typedef struct {
    char nombre[NOMBRE_MAX];
    char ruta[RUTA_MAX];
    uint32_t bytes;
    int dir;
} entry;

typedef struct {
    entry items[MAX_ITEMS];
    int n;
    char cwd[RUTA_MAX];
    char msg[96];
    int err;
    int sel;            /* indice seleccionado, -1 ninguno */
    int pend_mode;      /* confirmacion pendiente sobre sel */
    int suppress_click; /* ignorar click tras long press */
    lv_obj_t *path_lbl;
    lv_obj_t *msg_lbl;
    lv_obj_t *list;
} fm_st;

static void lv_clean(lv_obj_t *o)
{
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_outline_width(o, 0, 0);
    lv_obj_set_style_shadow_width(o, 0, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(o, LV_OBJ_FLAG_EVENT_BUBBLE);
}

static lv_obj_t *mk_lbl(lv_obj_t *p, int x, int y, const char *t,
                        uint32_t c, const lv_font_t *f)
{
    lv_obj_t *l = lv_label_create(p);
    if (x >= 0) lv_obj_set_pos(l, x, y);
    lv_label_set_text(l, t ? t : "");
    lv_obj_set_style_text_font(l, f ? f : &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(c), 0);
    lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(l, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(l, LV_OBJ_FLAG_EVENT_BUBBLE);
    return l;
}

static lv_obj_t *caja(lv_obj_t *p, int x, int y, int w, int h, uint32_t c)
{
    lv_obj_t *o = lv_obj_create(p);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_clean(o);
    lv_obj_set_style_bg_color(o, lv_color_hex(c), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    return o;
}

static void set_msg(fm_st *s, const char *t, int err)
{
    s->err = err ? 1 : 0;
    snprintf(s->msg, sizeof s->msg, "%s", t ? t : "");
}

static void clear_pend(fm_st *s)
{
    s->pend_mode = PEND_NONE;
}

static void unir_ruta(char *dst, size_t cap, const char *base, const char *nombre)
{
    size_t n;
    if (!base || !*base || strcmp(base, "/") == 0)
    {
        snprintf(dst, cap, "/%s", nombre);
        return;
    }
    n = strlen(base);
    while (n > 0 && base[n - 1] == '/') n--;
    snprintf(dst, cap, "%.*s/%s", (int)n, base, nombre);
}

static void subir_ruta(char *r, size_t cap)
{
    size_t n = strlen(r);
    char *p;
    while (n > 1 && r[n - 1] == '/') r[--n] = '\0';
    if (n <= 1) { snprintf(r, cap, "/"); return; }
    p = strrchr(r, '/');
    if (!p || p == r) r[1] = '\0'; else *p = '\0';
}

static void fmt_tam(uint32_t b, char *dst, size_t cap)
{
    if (b < 1024)
        snprintf(dst, cap, "%u B", (unsigned)b);
    else if (b < 1024UL * 1024UL)
        snprintf(dst, cap, "%u KB", (unsigned)(b / 1024UL));
    else
        snprintf(dst, cap, "%u MB", (unsigned)(b / (1024UL * 1024UL)));
}

static void add_entry(fm_st *s, const char *nombre, const char *ruta,
                      int dir, uint32_t bytes)
{
    entry *e;
    if (s->n >= MAX_ITEMS) return;
    e = &s->items[s->n++];
    memset(e, 0, sizeof *e);
    snprintf(e->nombre, sizeof e->nombre, "%s", nombre);
    snprintf(e->ruta, sizeof e->ruta, "%s", ruta);
    e->dir = dir ? 1 : 0;
    e->bytes = bytes;
}

static int cmp_entry(const void *a, const void *b)
{
    const entry *ea = (const entry *)a;
    const entry *eb = (const entry *)b;
    int pa, pb;
    pa = (strcmp(ea->nombre, "..") == 0) ? 0 : (ea->dir ? 1 : 2);
    pb = (strcmp(eb->nombre, "..") == 0) ? 0 : (eb->dir ? 1 : 2);
    if (pa != pb) return pa - pb;
    return strcmp(ea->nombre, eb->nombre);
}

static void listar(fm_st *s)
{
    FL_DIR d;
    fl_dirent ent;
    char ruta[RUTA_MAX];

    s->n = 0;
    if (!fs_mounted())
    {
        set_msg(s, "No hay volumen FAT montado", 1);
        return;
    }

    if (strcmp(s->cwd, "/") != 0)
    {
        char padre[RUTA_MAX];
        snprintf(padre, sizeof padre, "%s", s->cwd);
        subir_ruta(padre, sizeof padre);
        add_entry(s, "..", padre, 1, 0);
    }

    if (fl_opendir(s->cwd, &d) == NULL)
    {
        set_msg(s, "No se pudo abrir el directorio", 1);
        return;
    }
    while (fl_readdir(&d, &ent) == 0)
    {
        if (ent.filename[0] == '\0') continue;
        if (strcmp(ent.filename, ".") == 0 || strcmp(ent.filename, "..") == 0)
            continue;
        unir_ruta(ruta, sizeof ruta, s->cwd, ent.filename);
        add_entry(s, ent.filename, ruta, ent.is_dir ? 1 : 0,
                  ent.is_dir ? 0 : (uint32_t)ent.size);
    }
    fl_closedir(&d);

    if (s->n > 1)
        qsort(s->items + ((strcmp(s->items[0].nombre, "..") == 0) ? 1 : 0),
              (size_t)(s->n - ((strcmp(s->items[0].nombre, "..") == 0) ? 1 : 0)),
              sizeof(entry), cmp_entry);
    else if (s->n == 1 && strcmp(s->items[0].nombre, "..") != 0)
        qsort(s->items, 1, sizeof(entry), cmp_entry);

    if (s->msg[0] == '\0')
    {
        char b[48];
        int dirs = 0, files = 0, i;
        for (i = 0; i < s->n; i++)
        {
            if (strcmp(s->items[i].nombre, "..") == 0) continue;
            if (s->items[i].dir) dirs++; else files++;
        }
        snprintf(b, sizeof b, "%d dir, %d archivo(s)", dirs, files);
        set_msg(s, b, 0);
    }
}

static void recargar(fm_st *s, int reset_sel);
static void row_event(lv_event_t *e);

static void render_full(fm_st *s)
{
    int i;
    if (s->path_lbl) lv_label_set_text(s->path_lbl, s->cwd);
    if (s->msg_lbl)
    {
        lv_label_set_text(s->msg_lbl, s->msg);
        lv_obj_set_style_text_color(s->msg_lbl,
            lv_color_hex(s->err ? ROJO : (s->pend_mode ? AMAR : MUTED)), 0);
    }

    lv_obj_clean(s->list);
    for (i = 0; i < s->n; i++)
    {
        entry *e = &s->items[i];
        lv_obj_t *row = lv_obj_create(s->list);
        lv_obj_t *ln, *ld, *ls;
        char det[32], tam[16];

        lv_obj_set_size(row, 296, 36);
        lv_obj_set_style_pad_all(row, 0, 0);
        lv_obj_set_style_radius(row, 8, 0);
        lv_obj_set_style_bg_color(row,
            lv_color_hex((i == s->sel) ? SEL_BG : FILA_BG), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(row,
            (i == s->sel && s->pend_mode) ? 1 : 0, 0);
        lv_obj_set_style_border_color(row,
            lv_color_hex(s->pend_mode == PEND_TREE ? ROJO : AMAR), 0);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(row, LV_OBJ_FLAG_EVENT_BUBBLE);
        lv_obj_set_user_data(row, (void *)(intptr_t)i);
        lv_obj_add_event_cb(row, row_event, LV_EVENT_CLICKED, s);
        lv_obj_add_event_cb(row, row_event, LV_EVENT_LONG_PRESSED, s);

        if (e->dir)
        {
            snprintf(det, sizeof det, (strcmp(e->nombre, "..") == 0) ? "Padre" : "Carpeta");
            snprintf(tam, sizeof tam, "<DIR>");
        }
        else
        {
            snprintf(det, sizeof det, "Archivo");
            fmt_tam(e->bytes, tam, sizeof tam);
        }

        ln = mk_lbl(row, 8, 2, e->nombre, TEXTO, &lv_font_montserrat_14);
        lv_obj_set_width(ln, 168);
        lv_label_set_long_mode(ln, LV_LABEL_LONG_DOT);

        ld = mk_lbl(row, 182, 11, det, MUTED, &lv_font_unscii_8);
        lv_obj_set_width(ld, 54);

        ls = mk_lbl(row, 238, 11, tam, MUTED, &lv_font_unscii_8);
        lv_obj_set_width(ls, 52);
        lv_obj_set_style_text_align(ls, LV_TEXT_ALIGN_RIGHT, 0);
    }
}

static void recargar(fm_st *s, int reset_sel)
{
    int old_sel = s->sel;
    clear_pend(s);
    s->msg[0] = '\0';
    s->err = 0;
    s->sel = reset_sel ? -1 : old_sel;
    listar(s);
    if (s->sel >= s->n) s->sel = -1;
    render_full(s);
}

static void do_back(fm_st *s)
{
    if (strcmp(s->cwd, "/") == 0)
    {
        set_msg(s, "Ya estas en la raiz", 0);
        clear_pend(s);
        render_full(s);
        return;
    }
    subir_ruta(s->cwd, sizeof s->cwd);
    recargar(s, 1);
}

static void do_delete(fm_st *s)
{
    entry ecopy;
    char b[96];
    int idx = s->sel;
    int mode = s->pend_mode;
    int ok;

    if (idx < 0 || idx >= s->n)
    {
        set_msg(s, "Selecciona un archivo o carpeta", 1);
        clear_pend(s);
        render_full(s);
        return;
    }
    ecopy = s->items[idx];
    if (strcmp(ecopy.nombre, "..") == 0)
    {
        set_msg(s, "No se puede eliminar ..", 1);
        clear_pend(s);
        render_full(s);
        return;
    }

    if (mode == PEND_NONE)
    {
        /* primer toque en Eliminar: pedir confirmacion */
        s->pend_mode = ecopy.dir ? PEND_DIR : PEND_FILE;
        if (ecopy.dir)
            set_msg(s, "Eliminar: otra vez borra carpeta vacia", 0);
        else
            set_msg(s, "Eliminar: otra vez confirma archivo", 0);
        render_full(s);
        return;
    }

    if (mode == PEND_FILE)
    {
        ok = fl_remove(ecopy.ruta);
        clear_pend(s);
        if (ok == 0)
        {
            snprintf(b, sizeof b, "Eliminado: %.50s", ecopy.nombre);
            recargar(s, 1);
            set_msg(s, b, 0);
        }
        else
        {
            set_msg(s, "Error al eliminar archivo", 1);
        }
        render_full(s);
        return;
    }

    if (mode == PEND_DIR)
    {
        ok = fl_removedirectory(ecopy.ruta);
        if (ok == 0)
        {
            snprintf(b, sizeof b, "Carpeta borrada: %.44s", ecopy.nombre);
            clear_pend(s);
            recargar(s, 1);
            set_msg(s, b, 0);
            render_full(s);
            return;
        }
        /* no vacia u otro error: ofrecer recursivo */
        s->pend_mode = PEND_TREE;
        set_msg(s, "No vacia: Eliminar otra vez = borrado recursivo", 1);
        render_full(s);
        return;
    }

    if (mode == PEND_TREE)
    {
        ok = fs_remove_tree(ecopy.ruta);
        clear_pend(s);
        if (ok == OK)
        {
            snprintf(b, sizeof b, "Borrado recursivo: %.44s", ecopy.nombre);
            recargar(s, 1);
            set_msg(s, b, 0);
        }
        else
        {
            set_msg(s, "Error en borrado recursivo", 1);
        }
        render_full(s);
        return;
    }
}

static void row_event(lv_event_t *e)
{
    fm_st *s = (fm_st *)lv_event_get_user_data(e);
    lv_obj_t *t = lv_event_get_target(e);
    lv_event_code_t code = lv_event_get_code(e);
    int idx = (int)(intptr_t)lv_obj_get_user_data(t);

    if (!s || idx < 0 || idx >= s->n) return;

    if (code == LV_EVENT_LONG_PRESSED)
    {
        entry *en = &s->items[idx];
        s->suppress_click = 1;
        if (strcmp(en->nombre, "..") == 0) return;
        /* selecciona (util para carpetas sin entrar) y prepara borrado */
        s->sel = idx;
        if (en->dir)
        {
            s->pend_mode = PEND_DIR;
            set_msg(s, "Carpeta seleccionada: usa Eliminar", 0);
        }
        else
        {
            s->pend_mode = PEND_FILE;
            set_msg(s, "Archivo seleccionado: usa Eliminar", 0);
        }
        render_full(s);
        return;
    }

    if (code == LV_EVENT_CLICKED)
    {
        entry *en = &s->items[idx];
        if (s->suppress_click)
        {
            s->suppress_click = 0;
            return;
        }

        if (en->dir)
        {
            char nuevo[RUTA_MAX];
            clear_pend(s);
            s->sel = -1;
            if (strcmp(en->nombre, "..") == 0)
            {
                subir_ruta(s->cwd, sizeof s->cwd);
            }
            else
            {
                unir_ruta(nuevo, sizeof nuevo, s->cwd, en->nombre);
                if (fl_is_dir(nuevo))
                    snprintf(s->cwd, sizeof s->cwd, "%s", nuevo);
                else
                {
                    set_msg(s, "No se pudo entrar al directorio", 1);
                    render_full(s);
                    return;
                }
            }
            recargar(s, 1);
            return;
        }

        /* archivo: seleccionar / deseleccionar */
        if (s->sel == idx)
        {
            s->sel = -1;
            clear_pend(s);
            set_msg(s, "Seleccion cancelada", 0);
        }
        else
        {
            s->sel = idx;
            clear_pend(s);
            set_msg(s, "Archivo seleccionado", 0);
        }
        render_full(s);
        return;
    }
}

static void back_event(lv_event_t *e)
{
    fm_st *s = (fm_st *)lv_event_get_user_data(e);
    if (!s) return;
    clear_pend(s);
    do_back(s);
}

static void del_event(lv_event_t *e)
{
    fm_st *s = (fm_st *)lv_event_get_user_data(e);
    if (!s) return;
    do_delete(s);
}

static void destroy_event(lv_event_t *e)
{
    fm_st *s = (fm_st *)lv_event_get_user_data(e);
    if (s) psram_free(s);
}

static lv_obj_t *mk_btn(lv_obj_t *p, int x, int y, int w, int h,
                        const char *txt, uint32_t color,
                        lv_event_cb_t cb, void *ud)
{
    lv_obj_t *b = lv_btn_create(p);
    lv_obj_t *l;
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    lv_obj_set_style_pad_all(b, 0, 0);
    lv_obj_set_style_radius(b, 8, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(b, 0, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_add_flag(b, LV_OBJ_FLAG_EVENT_BUBBLE);
    if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);
    l = mk_lbl(b, 0, 0, txt, TEXTO, &lv_font_montserrat_14);
    lv_obj_center(l);
    return b;
}

lv_obj_t *app_gestor_archivos(lv_obj_t *parent)
{
    fm_st *s = (fm_st *)psram_malloc(sizeof(*s));
    lv_obj_t *v, *bar, *hdr;

    if (!s) return NULL;
    memset(s, 0, sizeof(*s));
    snprintf(s->cwd, sizeof s->cwd, "/");
    s->sel = -1;
    clear_pend(s);

    v = lv_obj_create(parent);
    lv_obj_set_size(v, 320, 480);
    lv_clean(v);
    lv_obj_set_style_bg_color(v, lv_color_hex(BG_TOP), 0);
    lv_obj_set_style_bg_grad_color(v, lv_color_hex(BG_BOT), 0);
    lv_obj_set_style_bg_grad_dir(v, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(v, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(v, destroy_event, LV_EVENT_DELETE, s);

    /* barra superior con botones */
    bar = caja(v, 0, 0, 320, 40, BG_TOP);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(LINEA), 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    mk_btn(bar, 6, 5, 70, 30, "Atras", 0x334155UL, back_event, s);
    mk_lbl(bar, 118, 11, "Archivos", TEXTO, &lv_font_montserrat_14);
    mk_btn(bar, 230, 5, 84, 30, "Eliminar", 0x7F1D1DUL, del_event, s);

    /* ruta */
    s->path_lbl = mk_lbl(v, 10, 46, "/", MUTED, &lv_font_unscii_8);
    lv_obj_set_width(s->path_lbl, 300);
    lv_label_set_long_mode(s->path_lbl, LV_LABEL_LONG_DOT);

    /* mensaje */
    s->msg_lbl = mk_lbl(v, 10, 62, "", MUTED, &lv_font_unscii_8);
    lv_obj_set_width(s->msg_lbl, 300);

    /* cabecera */
    hdr = caja(v, 8, 78, 304, 16, 0x000000UL);
    lv_obj_set_style_bg_opa(hdr, LV_OPA_TRANSP, 0);
    mk_lbl(hdr, 8, 2, "Nombre", MUTED, &lv_font_unscii_8);
    mk_lbl(hdr, 182, 2, "Detalle", MUTED, &lv_font_unscii_8);
    mk_lbl(hdr, 248, 2, "Tamano", MUTED, &lv_font_unscii_8);

    /* lista con scroll */
    s->list = lv_obj_create(v);
    lv_obj_set_pos(s->list, 8, 96);
    lv_obj_set_size(s->list, 304, 378);
    lv_obj_set_style_pad_all(s->list, 4, 0);
    lv_obj_set_style_pad_row(s->list, 4, 0);
    lv_obj_set_style_border_width(s->list, 0, 0);
    lv_obj_set_style_bg_opa(s->list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_radius(s->list, 0, 0);
    lv_obj_set_flex_flow(s->list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(s->list, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_START);
    lv_obj_set_scroll_dir(s->list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(s->list, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_add_flag(s->list, LV_OBJ_FLAG_EVENT_BUBBLE);

    recargar(s, 1);
    return v;
}
