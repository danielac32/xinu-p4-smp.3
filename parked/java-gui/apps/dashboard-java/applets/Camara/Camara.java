import esp32p4.LVGL;

/**
 * Camara — visor con degradado, sol, edificio, rejilla 3x3 y controles.
 */
public class Camara {

    static final int BG = 0x0b1220;

    static int[] modos = new int[4];
    static int[] rejilla = new int[4];
    static int flashBtn, shutter, miniatura, pillFlash, pillRes;
    static int modoActual, flashEstado, estadoZoom;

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

    static int boton(int p, int x, int y, int w, int h, String s, int bg) {
        int b = LVGL.btnCreate(p);
        limpio(b);
        LVGL.objSetPos(b, x, y);
        LVGL.objSetSize(b, w, h);
        LVGL.setRadius(b, 8, LVGL.PART_MAIN);
        LVGL.setBgColor(b, bg, LVGL.PART_MAIN);
        LVGL.setBorderColor(b, 0x2a3a55, LVGL.PART_MAIN);
        LVGL.setBorderWidth(b, 1, LVGL.PART_MAIN);
        int t = lbl(b, 0, 0, s, LVGL.FONT_UNSCII_8, 0xeaf2ff);
        LVGL.objSetAlign(t, LVGL.ALIGN_CENTER);
        return b;
    }

    static int mezcla(int a, int b, int t) {
        int ar = (a >> 16) & 255;
        int ag = (a >> 8) & 255;
        int ab = a & 255;
        int br = (b >> 16) & 255;
        int bg = (b >> 8) & 255;
        int bb = b & 255;
        int r = ar + (br - ar) * t / 100;
        int g = ag + (bg - ag) * t / 100;
        int az = ab + (bb - ab) * t / 100;
        return (r << 16) | (g << 8) | az;
    }

    static void luneta(int p, int cx, int cy, int size, int color, int opa) {
        int o = caja(p, cx - size / 2, cy - size / 2, size, size, color);
        LVGL.setRadius(o, 999, LVGL.PART_MAIN);
        LVGL.setBgOpa(o, opa, LVGL.PART_MAIN);
    }

    static void modo(int sel) {
        int i;
        modoActual = sel;
        for (i = 0; i < 4; i++) {
            LVGL.setBgColor(modos[i], i == modoActual ? 0x2563eb : 0x1a2740, LVGL.PART_MAIN);
        }
    }

    public static void init(int root) {
        int banner, visor, i, o, r, c;
        String[] nombres = { "VIDEO", "FOTO", "RETRATO", "PRO" };

        banner = caja(root, 0, 0, 320, 34, BG);
        lbl(banner, 8, 3, "Camara", LVGL.FONT_MONTSERRAT_14, 0xeaf2ff);
        lbl(banner, 250, 18, "12 MP", LVGL.FONT_UNSCII_8, 0x34d399);

        visor = caja(root, 0, 34, 320, 364, 0x16293d);
        for (i = 0; i < 14; i++) {
            caja(visor, 0, i * 26, 320, 26,
                 mezcla(0x2a5a82, 0x0c1826, i * 100 / 13));
        }

        /* Sol con halo */
        luneta(visor, 244, 78, 88, 0xffe08a, 20);
        luneta(visor, 244, 78, 64, 0xffe08a, 34);
        luneta(visor, 244, 78, 44, 0xffd25c, 180);
        luneta(visor, 244, 78, 30, 0xfff3b0, 255);

        /* Edificios y ventanas */
        caja(visor, 16, 246, 72, 118, 0x0c1420);
        caja(visor, 92, 286, 54, 78, 0x111c2b);
        caja(visor, 219, 268, 62, 96, 0x0e1724);
        for (r = 0; r < 5; r++) {
            for (c = 0; c < 3; c++) {
                caja(visor, 24 + c * 20, 258 + r * 20, 8, 8, 0x3b5573);
            }
        }
        for (r = 0; r < 3; r++) {
            for (c = 0; c < 2; c++) {
                caja(visor, 228 + c * 22, 280 + r * 22, 8, 10, 0x2d4764);
            }
        }

        /* Rejilla 3x3 */
        for (i = 0; i < 2; i++) {
            rejilla[i] = caja(visor, (i + 1) * 106, 0, 1, 364, 0xffffff);
            LVGL.setBgOpa(rejilla[i], 55, LVGL.PART_MAIN);
        }
        for (i = 0; i < 2; i++) {
            rejilla[i + 2] = caja(visor, 0, (i + 1) * 121, 320, 1, 0xffffff);
            LVGL.setBgOpa(rejilla[i + 2], 55, LVGL.PART_MAIN);
        }

        /* Cuadro de enfoque (4 esquinas) */
        caja(visor, 118, 162, 16, 2, 0xfacc15);
        caja(visor, 118, 162, 2, 16, 0xfacc15);
        caja(visor, 186, 162, 16, 2, 0xfacc15);
        caja(visor, 200, 162, 2, 16, 0xfacc15);
        caja(visor, 118, 242, 16, 2, 0xfacc15);
        caja(visor, 118, 228, 2, 16, 0xfacc15);
        caja(visor, 186, 242, 16, 2, 0xfacc15);
        caja(visor, 200, 228, 2, 16, 0xfacc15);

        /* Pastillas superiores */
        o = caja(visor, 8, 8, 56, 20, 0x0b1220);
        LVGL.setRadius(o, 999, LVGL.PART_MAIN);
        LVGL.setBgOpa(o, 170, LVGL.PART_MAIN);
        tEn(o, "HDR");
        o = caja(visor, 92, 8, 136, 20, 0x0b1220);
        LVGL.setRadius(o, 999, LVGL.PART_MAIN);
        LVGL.setBgOpa(o, 170, LVGL.PART_MAIN);
        pillRes = tEn(o, "12 MP - 4:3");
        o = caja(visor, 252, 8, 60, 20, 0x0b1220);
        LVGL.setRadius(o, 999, LVGL.PART_MAIN);
        LVGL.setBgOpa(o, 170, LVGL.PART_MAIN);
        pillFlash = tEn(o, "AUTO");

        /* Modos */
        for (i = 0; i < 4; i++) {
            modos[i] = boton(root, 8 + i * 78, 402, 76, 26, nombres[i], 0x1a2740);
        }
        modo(1);

        /* Obturador, miniatura e inversor */
        miniatura = caja(root, 20, 444, 40, 32, 0x1e293b);
        LVGL.setRadius(miniatura, 6, LVGL.PART_MAIN);
        lbl(miniatura, 5, 10, "IMG", LVGL.FONT_UNSCII_8, 0x9fb3d1);

        shutter = LVGL.btnCreate(root);
        limpio(shutter);
        LVGL.objSetPos(shutter, 138, 438);
        LVGL.objSetSize(shutter, 44, 44);
        LVGL.setRadius(shutter, 999, LVGL.PART_MAIN);
        LVGL.setBgColor(shutter, 0xffffff, LVGL.PART_MAIN);
        LVGL.setBorderColor(shutter, 0x4da3ff, LVGL.PART_MAIN);
        LVGL.setBorderWidth(shutter, 3, LVGL.PART_MAIN);

        flashBtn = boton(root, 260, 444, 52, 32, "AUTO", 0x1a2740);
        flashEstado = 0;
        estadoZoom = 0;
    }

    /** Etiqueta centrada dentro de una pastilla. */
    static int tEn(int p, String s) {
        int o = lbl(p, 0, 0, s, LVGL.FONT_UNSCII_8, 0xeaf2ff);
        LVGL.objSetAlign(o, LVGL.ALIGN_CENTER);
        return o;
    }

    public static void tick(int h) {
        int i;
        if (h == 0) return;
        for (i = 0; i < 4; i++) {
            if (h == modos[i]) {
                modo(i);
                return;
            }
        }
        if (h == flashBtn) {
            flashEstado = flashEstado + 1;
            if (flashEstado > 2) flashEstado = 0;
            if (flashEstado == 0) LVGL.labelSetText(pillFlash, "AUTO");
            else if (flashEstado == 1) LVGL.labelSetText(pillFlash, "ON");
            else LVGL.labelSetText(pillFlash, "OFF");
            return;
        }
        if (h == miniatura) {
            estadoZoom = estadoZoom + 1;
            if (estadoZoom > 2) estadoZoom = 0;
            if (estadoZoom == 0) LVGL.labelSetText(pillRes, "12 MP - 4:3");
            else if (estadoZoom == 1) LVGL.labelSetText(pillRes, "ZOOM 2x");
            else LVGL.labelSetText(pillRes, "ZOOM 4x");
            return;
        }
        if (h == shutter) {
            LVGL.labelSetText(pillRes, "FOTO guardada");
            flashEstado = 0;
            LVGL.labelSetText(pillFlash, "AUTO");
        }
    }

    public static void destroy() {
        int i;
        for (i = 0; i < 4; i++) {
            modos[i] = 0;
            rejilla[i] = 0;
        }
        flashBtn = 0;
        shutter = 0;
        miniatura = 0;
        pillFlash = 0;
        pillRes = 0;
        modoActual = 0;
        flashEstado = 0;
        estadoZoom = 0;
    }
}
