import esp32p4.LVGL;

/**
 * CalcGraficadora — lista de ecuaciones y lienzo con rejilla y curva.
 * La curva se dibuja con pequenos rectangulos (sin parser real).
 */
public class CalcGraficadora {

    static final int BG    = 0x0b1220;
    static final int CARD  = 0x1a2740;
    static final int TEXT  = 0xeaf2ff;
    static final int MUTED = 0x9fb3d1;
    static final int REJILLA = 0x1c2b44;
    static final int EJE    = 0x3a4d6b;
    static final int CURVA  = 0x4da3ff;

    static final String[] ECUACIONES = { "y = x^2 - 4", "y = sin(x)", "y = 2x + 1" };

    static int[] curva = new int[60];
    static int[] eqLbl = new int[3];
    static int btnMas, btnMenos, btnAgregar, panelSimbolos;
    static int zoom, visibles, simbolosOcultos;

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

    static int boton(int p, int x, int y, int w, int h, String s) {
        int b = LVGL.btnCreate(p);
        limpio(b);
        LVGL.objSetPos(b, x, y);
        LVGL.objSetSize(b, w, h);
        LVGL.setRadius(b, 8, LVGL.PART_MAIN);
        LVGL.setBgColor(b, CARD, LVGL.PART_MAIN);
        LVGL.setBorderColor(b, 0x2a3a55, LVGL.PART_MAIN);
        LVGL.setBorderWidth(b, 1, LVGL.PART_MAIN);
        int t = lbl(b, 0, 0, s, LVGL.FONT_MONTSERRAT_14, TEXT);
        LVGL.objSetAlign(t, LVGL.ALIGN_CENTER);
        return b;
    }

    static void dibujarCurva() {
        int i, t, yy;
        for (i = 0; i < 60; i++) {
            t = i - 30;
            yy = 126 - (t * t) / zoom;
            if (yy < 2) yy = 2;
            if (yy > 244) yy = 244;
            LVGL.objSetPos(curva[i], 8 + i * 5, 140 + yy);
        }
    }

    public static void init(int root) {
        int banner, lista, lienzo, i, x, y;

        banner = caja(root, 0, 0, 320, 34, BG);
        lbl(banner, 8, 3, "Graficadora", LVGL.FONT_MONTSERRAT_14, TEXT);
        lbl(banner, 130, 18, "y=f(x)", LVGL.FONT_UNSCII_8, 0x34d399);

        lista = caja(root, 8, 40, 304, 92, 0x0f1828);
        LVGL.setBorderColor(lista, 0x243349, LVGL.PART_MAIN);
        LVGL.setBorderWidth(lista, 1, LVGL.PART_MAIN);
        lbl(lista, 8, 3, "ECUACIONES", LVGL.FONT_UNSCII_8, MUTED);
        caja(lista, 8, 21, 8, 8, 0xfacc15);
        eqLbl[0] = lbl(lista, 22, 18, ECUACIONES[0], LVGL.FONT_MONTSERRAT_14, TEXT);
        caja(lista, 8, 43, 8, 8, 0x4da3ff);
        eqLbl[1] = lbl(lista, 22, 40, ECUACIONES[1], LVGL.FONT_MONTSERRAT_14, TEXT);
        caja(lista, 8, 65, 8, 8, 0x34d399);
        eqLbl[2] = lbl(lista, 22, 62, ECUACIONES[2], LVGL.FONT_MONTSERRAT_14, TEXT);

        lienzo = caja(root, 8, 140, 304, 252, 0x07101e);
        LVGL.setBorderColor(lienzo, 0x243349, LVGL.PART_MAIN);
        LVGL.setBorderWidth(lienzo, 1, LVGL.PART_MAIN);
        for (i = 1; i < 10; i++) {
            caja(lienzo, i * 30, 1, 1, 250, REJILLA);
        }
        for (i = 1; i < 8; i++) {
            caja(lienzo, 1, i * 31, 302, 1, REJILLA);
        }
        caja(lienzo, 152, 1, 1, 250, EJE);
        caja(lienzo, 1, 126, 302, 1, EJE);

        zoom = 12;
        visibles = 3;
        for (i = 0; i < 60; i++) {
            curva[i] = caja(lienzo, 8, 140, 3, 3, CURVA);
            LVGL.setRadius(curva[i], 2, LVGL.PART_MAIN);
        }
        dibujarCurva();

        btnMas     = boton(root, 8, 400, 60, 28, "+");
        btnMenos   = boton(root, 74, 400, 60, 28, "-");
        btnAgregar = boton(root, 140, 400, 172, 28, "Agregar");

        panelSimbolos = caja(root, 8, 436, 304, 38, CARD);
        lbl(panelSimbolos, 10, 10, "x   y   +   -   ^   sin   cos   (   )   /",
            LVGL.FONT_UNSCII_8, 0x9fb3d1);
        simbolosOcultos = 1;
        LVGL.objAddFlag(panelSimbolos, LVGL.FLAG_HIDDEN);
    }

    public static void tick(int h) {
        int i;
        if (h == 0) return;
        if (h == btnMas) {
            zoom = zoom - 2;
            if (zoom < 6) zoom = 6;
            dibujarCurva();
            return;
        }
        if (h == btnMenos) {
            zoom = zoom + 2;
            if (zoom > 24) zoom = 24;
            dibujarCurva();
            return;
        }
        if (h == btnAgregar) {
            if (simbolosOcultos == 1) {
                LVGL.objClearFlag(panelSimbolos, LVGL.FLAG_HIDDEN);
                simbolosOcultos = 0;
            } else {
                LVGL.objAddFlag(panelSimbolos, LVGL.FLAG_HIDDEN);
                simbolosOcultos = 1;
            }
            if (visibles < 3) {
                visibles++;
                i = visibles - 1;
                LVGL.labelSetText(eqLbl[i], "y = " + visibles + "x + " + visibles);
            } else {
                LVGL.labelSetText(eqLbl[2], "y = x^3 + 2");
            }
        }
    }

    public static void destroy() {
        int i;
        for (i = 0; i < 60; i++) curva[i] = 0;
        for (i = 0; i < 3; i++) eqLbl[i] = 0;
        btnMas = 0;
        btnMenos = 0;
        btnAgregar = 0;
        panelSimbolos = 0;
        zoom = 0;
        visibles = 0;
        simbolosOcultos = 0;
    }
}
