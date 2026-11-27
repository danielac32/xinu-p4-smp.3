import esp32p4.LVGL;
import esp32p4.Net;
import esp32p4.Sys;

/**
 * Clima — cielo degradado, sol, nubes moviles y hora de red.
 */
public class Clima {

    static final int BG = 0x0b1220;

    static int[] nubes = new int[9];
    static int[] nubeX = new int[3];
    static int[] nubeY = new int[3];
    static int btnActualizar, lblHora, lblFecha, estado;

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

    static void dibujarNubes() {
        int i, j, x, y;
        for (i = 0; i < 3; i++) {
            for (j = 0; j < 3; j++) {
                x = nubeX[i] + j * 16;
                y = nubeY[i] + (j == 1 ? -6 : 0);
                LVGL.objSetPos(nubes[i * 3 + j], x, y);
            }
        }
    }

    public static void init(int root) {
        int banner, fondo, i, o, b;

        banner = caja(root, 0, 0, 320, 34, BG);
        lbl(banner, 8, 3, "Clima", LVGL.FONT_MONTSERRAT_14, 0xeaf2ff);
        lbl(banner, 88, 18, "Caracas, Venezuela", LVGL.FONT_UNSCII_8, 0x9fb3d1);

        fondo = caja(root, 0, 34, 320, 446, 0x1e5fa8);
        for (i = 0; i < 16; i++) {
            caja(fondo, 0, i * 28, 320, 28, mezcla(0x2a7fd4, 0x0b1d33, i * 100 / 15));
        }

        luneta(fondo, 242, 86, 110, 0xffd166, 18);
        luneta(fondo, 242, 86, 78, 0xffd166, 40);
        luneta(fondo, 242, 86, 52, 0xffe08a, 235);

        nubeX[0] = 22;
        nubeY[0] = 118;
        nubeX[1] = 130;
        nubeY[1] = 158;
        nubeX[2] = 236;
        nubeY[2] = 196;
        for (i = 0; i < 9; i++) {
            nubes[i] = caja(fondo, 0, 0, 30, 14, 0xe8f1fa);
            LVGL.setRadius(nubes[i], 999, LVGL.PART_MAIN);
            LVGL.setBgOpa(nubes[i], 210, LVGL.PART_MAIN);
        }
        dibujarNubes();

        lbl(fondo, 20, 56, "28", LVGL.FONT_MONTSERRAT_26, 0xffffff);
        lbl(fondo, 82, 72, "o C", LVGL.FONT_UNSCII_8, 0xeaf2ff);
        lbl(fondo, 20, 100, "Despejado", LVGL.FONT_MONTSERRAT_14, 0xffffff);
        lbl(fondo, 20, 126, "MAX 32 / MIN 22", LVGL.FONT_UNSCII_8, 0xdbeafe);

        /* Tres tarjetas */
        caja(root, 8, 258, 100, 60, 0x152238);
        caja(root, 110, 258, 100, 60, 0x152238);
        caja(root, 212, 258, 100, 60, 0x152238);
        lbl(root, 14, 262, "Humedad", LVGL.FONT_UNSCII_8, 0x9fb3d1);
        lbl(root, 116, 262, "Viento", LVGL.FONT_UNSCII_8, 0x9fb3d1);
        lbl(root, 218, 262, "UV", LVGL.FONT_UNSCII_8, 0x9fb3d1);
        lbl(root, 14, 280, "78%", LVGL.FONT_MONTSERRAT_14, 0x7dd3fc);
        lbl(root, 116, 280, "12 km/h", LVGL.FONT_MONTSERRAT_14, 0x7dd3fc);
        lbl(root, 218, 280, "6 Alta", LVGL.FONT_MONTSERRAT_14, 0xfacc15);

        o = caja(root, 8, 328, 304, 92, 0x0f1828);
        LVGL.setRadius(o, 10, LVGL.PART_MAIN);
        lbl(o, 10, 6, "Hora de red (Caracas)", LVGL.FONT_UNSCII_8, 0x9fb3d1);
        lblHora = lbl(o, 10, 24, Sys.timeText(), LVGL.FONT_MONTSERRAT_26, 0xeaf2ff);
        lblFecha = lbl(o, 10, 62, Sys.dateText(), LVGL.FONT_UNSCII_8, 0x34d399);

        b = LVGL.btnCreate(root);
        limpio(b);
        LVGL.objSetPos(b, 60, 428);
        LVGL.objSetSize(b, 200, 30);
        LVGL.setRadius(b, 10, LVGL.PART_MAIN);
        LVGL.setBgColor(b, 0x2563eb, LVGL.PART_MAIN);
        o = lbl(b, 0, 0, "Actualizar desde internet", LVGL.FONT_UNSCII_8, 0xffffff);
        LVGL.objSetAlign(o, LVGL.ALIGN_CENTER);
        btnActualizar = b;

        estado = lbl(root, 10, 464, "Datos locales - pulsa para sincronizar",
                     LVGL.FONT_UNSCII_8, 0x9fb3d1);
        LVGL.objSetWidth(estado, 300);
    }

    public static void tick(int h) {
        int i;
        if (h == 0) {
            for (i = 0; i < 3; i++) {
                nubeX[i] = nubeX[i] + 1;
                if (nubeX[i] > 300) nubeX[i] = -50;
            }
            dibujarNubes();
            return;
        }
        if (h == btnActualizar) {
            LVGL.labelSetText(lblHora, Sys.timeText());
            LVGL.labelSetText(lblFecha, Sys.dateText());
            if (Net.isConnected() == 1) {
                LVGL.labelSetText(estado, "Actualizado desde internet");
            } else {
                LVGL.labelSetText(estado, "Sin red - usando hora local");
            }
        }
    }

    public static void destroy() {
        int i;
        for (i = 0; i < 9; i++) nubes[i] = 0;
        for (i = 0; i < 3; i++) {
            nubeX[i] = 0;
            nubeY[i] = 0;
        }
        btnActualizar = 0;
        lblHora = 0;
        lblFecha = 0;
        estado = 0;
    }
}
