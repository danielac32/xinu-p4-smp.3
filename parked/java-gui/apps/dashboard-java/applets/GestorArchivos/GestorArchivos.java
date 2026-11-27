import esp32p4.LVGL;

/**
 * GestorArchivos.class — applet Java del dashboard.
 *
 * Replica de ui/app_gestor-archivos.c: banner con Atras/Archivos/Eliminar,
 * ruta, mensaje, cabecera Nombre/Detalle/Tamano y lista de filas con icono.
 * El contenido de la FAT se simula con entradas fijas: la appletNavigation
 * solo mueve un indice de nivel y selecciona/borra filas del array.
 *
 * Contrato: init(root) crea los widgets, tick(h) atiende CLICKED (h=0 es el
 * periodicity) y destroy() suelta el estado sin borrar el root.
 */
public class GestorArchivos {

    /* paleta (RGB565, misma que la vista C) */
    static final int C_BG    = 0x121b2f;
    static final int C_TEXTO = 0xeaf2ff;
    static final int C_MUTED = 0x9fb3d1;
    static final int C_LINEA = 0x1b2638;
    static final int C_FILA  = 0x162238;
    static final int C_SEL   = 0x243349;
    static final int C_ROJO  = 0xf87171;
    static final int C_AMAR  = 0xfbbf24;

    static final int MAX = 8;

    /* rutas simuladas, indice = nivel */
    static String[] rutas = {
        "/", "/java", "/apps", "/sdcard", "/java/sdk", "/apps/notas"
    };

    /* estado */
    static int nivel, sel, pend;
    static int pathL, msgL, lista, btnAtras, btnDel;
    static int[] filaH = new int[MAX];
    static String[] nom = new String[MAX];
    static int[] tip = new int[MAX];
    static int[] tam = new int[MAX];
    static int n;

    /* El callback nativo encola un evento por cada objeto de la cadena de
     * burbujeo, siempre con el handle del objetivo original.  Registramos
     * todos los handles del subarbol clicable y descartamos repetidos. */
    static int[] clickH = new int[64];
    static int[] clickC = new int[64];
    static int nClick, nFijos, ultimo;

    static void reg(int h, int code) {
        if (h != 0 && nClick < 64) {
            clickH[nClick] = h;
            clickC[nClick] = code;
            nClick++;
        }
    }

    static int codigo(int h) {
        for (int i = 0; i < nClick; i++)
            if (clickH[i] == h) return clickC[i];
        return -1;
    }

    /* ---------------- helpers ---------------------------------------- */

    static void limpio(int o) {
        LVGL.objRemoveStyleAll(o);
        LVGL.objClearFlag(o, LVGL.FLAG_SCROLLABLE);
        LVGL.objAddFlag(o, LVGL.FLAG_EVENT_BUBBLE);
    }

    static int caja(int p, int x, int y, int w, int h, int c) {
        int o = LVGL.objCreate(p);
        limpio(o);
        LVGL.objSetPos(o, x, y);
        LVGL.objSetSize(o, w, h);
        LVGL.setBgColor(o, c, LVGL.PART_MAIN);
        LVGL.setBgOpa(o, 255, LVGL.PART_MAIN);
        return o;
    }

    static int lbl(int p, int x, int y, String s, int f, int c) {
        int o = LVGL.labelCreate(p);
        limpio(o);
        LVGL.objSetPos(o, x, y);
        LVGL.labelSetFont(o, f);
        LVGL.labelSetColor(o, c, LVGL.PART_MAIN);
        LVGL.labelSetText(o, s);
        return o;
    }

    static int boton(int p, int x, int y, int w, int h, String s, int c, int code) {
        int b = LVGL.btnCreate(p);
        limpio(b);
        LVGL.objSetPos(b, x, y);
        LVGL.objSetSize(b, w, h);
        LVGL.setRadius(b, 8, LVGL.PART_MAIN);
        LVGL.setBgColor(b, c, LVGL.PART_MAIN);
        LVGL.setBgOpa(b, 255, LVGL.PART_MAIN);
        int t = lbl(b, 0, 0, s, LVGL.FONT_MONTSERRAT_14, C_TEXTO);
        LVGL.objSetAlign(t, LVGL.ALIGN_CENTER);
        reg(b, code);
        reg(t, code);
        return b;
    }

    static void mensaje(String s, int color) {
        LVGL.labelSetText(msgL, s);
        LVGL.labelSetColor(msgL, color, LVGL.PART_MAIN);
    }

    static void poner(int i, String name, int dir, int bytes) {
        nom[i] = name;
        tip[i] = dir;
        tam[i] = bytes;
    }

    /* ---------------- modelo simulado -------------------------------- */

    static void listar() {
        if (nivel == 0) {
            n = 5;
            poner(0, "java", 1, 0);
            poner(1, "apps", 1, 0);
            poner(2, "sdcard", 1, 0);
            poner(3, "notas.txt", 0, 128);
            poner(4, "README.txt", 0, 64);
        } else if (nivel == 1) {
            n = 4;
            poner(0, "..", 1, 0);
            poner(1, "sdk", 1, 0);
            poner(2, "Hola.class", 0, 2048);
            poner(3, "demo.class", 0, 512);
        } else if (nivel == 2) {
            n = 4;
            poner(0, "..", 1, 0);
            poner(1, "notas", 1, 0);
            poner(2, "dashboard.class", 0, 4096);
            poner(3, "snake.class", 0, 1024);
        } else if (nivel == 3) {
            n = 4;
            poner(0, "..", 1, 0);
            poner(1, "DCIM", 1, 0);
            poner(2, "foto1.jpg", 0, 262144);
            poner(3, "musica.wav", 0, 524288);
        } else if (nivel == 4) {
            n = 3;
            poner(0, "..", 1, 0);
            poner(1, "LVGL.class", 0, 8192);
            poner(2, "IO.class", 0, 2048);
        } else {
            n = 3;
            poner(0, "..", 1, 0);
            poner(1, "notas.txt", 0, 256);
            poner(2, "tareas.txt", 0, 96);
        }
    }

    static String tamTxt(int b) {
        if (b < 1024) return "" + b + " B";
        return "" + (b / 1024) + " KB";
    }

    static void render() {
        int i;
        LVGL.labelSetText(pathL, rutas[nivel]);
        nClick = nFijos;   /* Atras y Eliminar siguen registrados */
        LVGL.objClean(lista);
        for (i = 0; i < n; i++) {
            int y = 100 + i * 40;
            int fondo = (i == sel) ? C_SEL : C_FILA;
            int row = caja(lista, 8, y, 296, 36, fondo);
            LVGL.setRadius(row, 8, LVGL.PART_MAIN);
            if (i == sel && pend != 0)
                LVGL.setBorderColor(row, pend == 3 ? C_ROJO : C_AMAR, LVGL.PART_MAIN);
            LVGL.setBorderWidth(row, (i == sel && pend != 0) ? 1 : 0, LVGL.PART_MAIN);
            filaH[i] = row;
            reg(row, 10 + i);

            /* icono de carpeta (ambar) o archivo (azul) */
            int ico = caja(row, 7, 8, 20, 20, tip[i] == 1 ? 0x9a6b12 : 0x244a70);
            LVGL.setRadius(ico, 5, LVGL.PART_MAIN);
            int letra = lbl(ico, 0, 0, tip[i] == 1 ? "D" : "F",
                            LVGL.FONT_UNSCII_8, C_TEXTO);
            LVGL.objSetAlign(letra, LVGL.ALIGN_CENTER);
            reg(ico, 10 + i);
            reg(letra, 10 + i);

            int t = lbl(row, 34, 8, nom[i], LVGL.FONT_MONTSERRAT_14, C_TEXTO);
            LVGL.objSetWidth(t, 140);
            LVGL.labelSetLongMode(t, LVGL.LABEL_LONG_DOT);
            reg(t, 10 + i);
            String det = tip[i] == 1
                ? (nom[i].indexOf("..") == 0 ? "Padre" : "Carpeta") : "Archivo";
            reg(lbl(row, 182, 11, det, LVGL.FONT_UNSCII_8, C_MUTED), 10 + i);
            reg(lbl(row, 246, 11, tip[i] == 1 ? "<DIR>" : tamTxt(tam[i]),
                    LVGL.FONT_UNSCII_8, C_MUTED), 10 + i);
        }
    }

    static void recargar(int resetSel) {
        pend = 0;
        if (resetSel != 0) sel = -1;
        listar();
        if (sel >= n) sel = -1;
        render();
    }

    static void atras() {
        pend = 0;
        if (nivel == 0) {
            mensaje("Ya estas en la raiz", C_MUTED);
            return;
        }
        if (nivel == 4) nivel = 1;
        else if (nivel == 5) nivel = 2;
        else nivel = 0;
        recargar(1);
        mensaje("Directorio padre", C_MUTED);
    }

    static void eliminar() {
        if (sel < 0 || sel >= n) {
            mensaje("Selecciona un archivo o carpeta", C_ROJO);
            pend = 0;
            render();
            return;
        }
        if (nom[sel].indexOf("..") == 0) {
            mensaje("No se puede eliminar ..", C_ROJO);
            pend = 0;
            render();
            return;
        }
        if (pend == 0) {
            pend = tip[sel] == 1 ? 2 : 1;
            mensaje(tip[sel] == 1 ? "Eliminar: otra vez borra carpeta"
                                  : "Eliminar: otra vez confirma archivo", C_AMAR);
            render();
            return;
        }
        String borrado = nom[sel];
        for (int i = sel; i < n - 1; i++) {
            nom[i] = nom[i + 1];
            tip[i] = tip[i + 1];
            tam[i] = tam[i + 1];
        }
        n--;
        recargar(1);
        mensaje("Eliminado: " + borrado, C_MUTED);
    }

    static void fila(int i) {
        pend = 0;
        if (tip[i] == 1) {
            if (nom[i].indexOf("..") == 0) {
                atras();
                return;
            }
            if (nivel == 0 && nom[i].indexOf("java") == 0) nivel = 1;
            else if (nivel == 0 && nom[i].indexOf("apps") == 0) nivel = 2;
            else if (nivel == 0 && nom[i].indexOf("sdcard") == 0) nivel = 3;
            else if (nivel == 1 && nom[i].indexOf("sdk") == 0) nivel = 4;
            else if (nivel == 2 && nom[i].indexOf("notas") == 0) nivel = 5;
            else if (nivel == 3 && nom[i].indexOf("DCIM") == 0) {
                mensaje("DCIM: 0 elementos", C_MUTED);
                render();
                return;
            }
            recargar(1);
            mensaje("Entrando en " + rutas[nivel], C_MUTED);
        } else if (sel == i) {
            sel = -1;
            mensaje("Seleccion cancelada", C_MUTED);
            render();
        } else {
            sel = i;
            mensaje("Archivo seleccionado", C_MUTED);
            render();
        }
    }

    /* ---------------- contrato --------------------------------------- */

    public static void init(int root) {
        nivel = 0;
        sel = -1;
        pend = 0;

        caja(root, 0, 0, 320, 40, C_BG);
        nClick = 0;
        btnAtras = boton(root, 6, 5, 70, 30, "Atras", 0x334155, 1);
        lbl(root, 118, 11, "Archivos", LVGL.FONT_MONTSERRAT_14, C_TEXTO);
        btnDel = boton(root, 230, 5, 84, 30, "Eliminar", 0x7f1d1d, 2);

        pathL = lbl(root, 10, 46, "/", LVGL.FONT_UNSCII_8, C_MUTED);
        LVGL.objSetWidth(pathL, 300);
        LVGL.labelSetLongMode(pathL, LVGL.LABEL_LONG_DOT);
        msgL = lbl(root, 10, 62, "", LVGL.FONT_UNSCII_8, C_MUTED);
        LVGL.objSetWidth(msgL, 300);

        int hdr = caja(root, 8, 78, 304, 16, 0x000000);
        LVGL.setBgOpa(hdr, 0, LVGL.PART_MAIN);
        lbl(hdr, 8, 2, "Nombre", LVGL.FONT_UNSCII_8, C_MUTED);
        lbl(hdr, 182, 2, "Detalle", LVGL.FONT_UNSCII_8, C_MUTED);
        lbl(hdr, 248, 2, "Tamano", LVGL.FONT_UNSCII_8, C_MUTED);

        lista = LVGL.objCreate(root);
        limpio(lista);
        LVGL.objSetPos(lista, 8, 96);
        LVGL.objSetSize(lista, 304, 378);
        LVGL.setBgOpa(lista, 0, LVGL.PART_MAIN);

        nFijos = nClick;
        recargar(1);
        mensaje("5 entradas (2 dir, 3 archivo(s))", C_MUTED);
    }

    public static void tick(int h) {
        if (h == 0) { ultimo = -1; return; }
        int code = codigo(h);
        if (code < 0 || code == ultimo) return;
        ultimo = code;
        if (code == 1) { atras(); return; }
        if (code == 2) { eliminar(); return; }
        if (code >= 10 && code - 10 < n) fila(code - 10);
    }

    public static void destroy() {
        nClick = 0;
        nFijos = 0;
        ultimo = -1;
        nivel = 0;
        sel = -1;
        pend = 0;
        pathL = 0;
        msgL = 0;
        lista = 0;
        btnAtras = 0;
        btnDel = 0;
        for (int i = 0; i < MAX; i++) filaH[i] = 0;
    }
}
