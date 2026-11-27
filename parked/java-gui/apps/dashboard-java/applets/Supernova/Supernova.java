import esp32p4.HW;
import esp32p4.LVGL;

/**
 * Supernova.class — applet del dashboard.
 *
 * Animacion por fases de una supernova: estrella, colapso, flash, expansion
 * y remanente.  Todo enteros: la tabla SIN da las direcciones de los
 * escombros sin llamar a Math.
 */
public class Supernova {

    static final int C_TEXT = 0xeaf2ff;
    static final int C_MUT  = 0x9fb3d1;
    static final int C_PAN  = 0x121a2b;
    static final int C_BD   = 0x26344c;
    static final int TOTAL  = 600;

    static final int[] SIN = {
        0, 38, 71, 92, 100, 92, 71, 38,
        0, -38, -71, -92, -100, -92, -71, -38
    };
    static final int[] DCOL = {
        0xffffff, 0xfff2b0, 0xffb347, 0xff6b35, 0xff3b5c, 0x9fd8ff
    };

    static int estrella, flash, prog, lblFase, lblTime;
    static int[] debris = new int[24];
    static int[] boton = new int[4];
    static int[] botonLbl = new int[4];
    static int nBot;

    static int t, vel, pausa;
    static int ultimoH, ultimoMs;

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

    static int boton(int p, int x, int y, int w, int h, String s) {
        int b = LVGL.btnCreate(p);
        limpio(b);
        LVGL.objSetPos(b, x, y);
        LVGL.objSetSize(b, w, h);
        LVGL.setRadius(b, 8, LVGL.PART_MAIN);
        LVGL.setBgColor(b, C_PAN, LVGL.PART_MAIN);
        LVGL.setBgOpa(b, 255, LVGL.PART_MAIN);
        LVGL.setBorderColor(b, C_BD, LVGL.PART_MAIN);
        LVGL.setBorderWidth(b, 1, LVGL.PART_MAIN);
        int tx = lbl(b, 0, 0, s, LVGL.FONT_UNSCII_8, C_TEXT);
        LVGL.objSetAlign(tx, LVGL.ALIGN_CENTER);
        boton[nBot] = b;
        botonLbl[nBot] = tx;
        nBot++;
        return nBot - 1;
    }

    static int idBoton(int h) {
        for (int i = 0; i < nBot; i++) {
            if (h == boton[i] || (botonLbl[i] != 0 && h == botonLbl[i])) return i;
        }
        return -1;
    }

    static String dos(int n) {
        if (n < 10) return "0" + n;
        return "" + n;
    }

    /* ---------------- actualizacion ---------------------------------- */

    static void actualizar() {
        int pct = t * 100 / TOTAL;
        if (pct > 100) pct = 100;
        LVGL.barSetValue(prog, pct);

        int seg = t / 50;
        LVGL.labelSetText(lblTime, "" + (seg / 60) + ":" + dos(seg % 60));

        if (t < 120) LVGL.labelSetText(lblFase, "Fase 1/5: estrella estable");
        else if (t < 240) LVGL.labelSetText(lblFase, "Fase 2/5: colapso del nucleo");
        else if (t < 320) LVGL.labelSetText(lblFase, "Fase 3/5: explosion");
        else if (t < 480) LVGL.labelSetText(lblFase, "Fase 4/5: expansion");
        else LVGL.labelSetText(lblFase, "Fase 5/5: remanente");

        /* estrella */
        if (t < 240) {
            int sz = 44 - t / 5;
            if (sz < 10) sz = 10;
            LVGL.objClearFlag(estrella, LVGL.FLAG_HIDDEN);
            LVGL.objSetSize(estrella, sz, sz);
            LVGL.objSetPos(estrella, 160 - sz / 2, 205 - sz / 2);
            if (t < 80) LVGL.setBgColor(estrella, 0xfff2b0, LVGL.PART_MAIN);
            else if (t < 160) LVGL.setBgColor(estrella, 0xffb347, LVGL.PART_MAIN);
            else LVGL.setBgColor(estrella, 0xff6b35, LVGL.PART_MAIN);
        } else if (t >= 320) {
            LVGL.objClearFlag(estrella, LVGL.FLAG_HIDDEN);
            LVGL.objSetSize(estrella, 14, 14);
            LVGL.objSetPos(estrella, 153, 198);
            LVGL.setBgColor(estrella, 0x9fd8ff, LVGL.PART_MAIN);
        } else {
            LVGL.objAddFlag(estrella, LVGL.FLAG_HIDDEN);
        }

        /* flash de la explosion */
        if (t >= 240 && t < 320) {
            int sz = 30 + (t - 240) * 3;
            LVGL.objClearFlag(flash, LVGL.FLAG_HIDDEN);
            LVGL.objSetSize(flash, sz, sz);
            LVGL.objSetPos(flash, 160 - sz / 2, 205 - sz / 2);
            LVGL.setBgOpa(flash, 255 - (t - 240) * 3, LVGL.PART_MAIN);
        } else {
            LVGL.objAddFlag(flash, LVGL.FLAG_HIDDEN);
        }

        /* escombros */
        for (int i = 0; i < 24; i++) {
            if (t < 240 || t >= 590) {
                LVGL.objAddFlag(debris[i], LVGL.FLAG_HIDDEN);
            } else {
                int a = (i * 3) & 15;
                int b = (a + 4) & 15;
                int d = (t - 240) * (1 + i % 3);
                if (d > 150) d = 150;
                int x = 160 + SIN[b] * d / 100;
                int y = 205 + SIN[a] * d / 100;
                LVGL.objClearFlag(debris[i], LVGL.FLAG_HIDDEN);
                LVGL.objSetPos(debris[i], x, y);
                LVGL.setBgColor(debris[i], DCOL[i % 6], LVGL.PART_MAIN);
            }
        }
    }

    /* ---------------- contrato --------------------------------------- */

    public static void init(int root) {
        caja(root, 0, 0, 320, 480, 0x000000);

        lbl(root, 10, 6, "SUPERNOVA", LVGL.FONT_MONTSERRAT_18, C_TEXT);
        lblFase = lbl(root, 10, 32, "Fase 1/5: estrella estable", LVGL.FONT_UNSCII_8, C_MUT);
        caja(root, 286, 12, 8, 8, 0xff2d55);
        lbl(root, 270, 30, "REC", LVGL.FONT_UNSCII_8, 0xff2d55);

        /* estrellas de fondo */
        for (int i = 0; i < 45; i++) {
            int x = (i * 71 + 13) % 316;
            int y = 52 + (i * 43) % 296;
            int c = (i % 7 == 0) ? 0x9fb3d1 : 0x3a4661;
            caja(root, x, y, 2, 2, c);
        }

        /* nebulosas */
        int[] nx = { 40, 250, 90, 230 };
        int[] ny = { 120, 150, 300, 320 };
        int[] nc = { 0x3b2b6b, 0x1c4a6b, 0x5b2440, 0x22405c };
        for (int i = 0; i < 4; i++) {
            int n = caja(root, nx[i] - 45, ny[i] - 45, 90, 90, nc[i]);
            LVGL.setRadius(n, 999, LVGL.PART_MAIN);
            LVGL.setBgOpa(n, 32, LVGL.PART_MAIN);
        }

        estrella = caja(root, 138, 183, 44, 44, 0xfff2b0);
        LVGL.setRadius(estrella, 999, LVGL.PART_MAIN);
        flash = caja(root, 60, 105, 200, 200, 0xffffff);
        LVGL.setRadius(flash, 999, LVGL.PART_MAIN);
        LVGL.objAddFlag(flash, LVGL.FLAG_HIDDEN);

        for (int i = 0; i < 24; i++) {
            debris[i] = caja(root, 160, 205, 4, 4, DCOL[i % 6]);
            LVGL.setRadius(debris[i], 999, LVGL.PART_MAIN);
            LVGL.objAddFlag(debris[i], LVGL.FLAG_HIDDEN);
        }

        /* progreso y timecode */
        prog = LVGL.barCreate(root);
        limpio(prog);
        LVGL.objSetPos(prog, 10, 362);
        LVGL.objSetSize(prog, 230, 10);
        LVGL.setRadius(prog, 999, LVGL.PART_MAIN);
        LVGL.setBgColor(prog, 0xff8a3d, LVGL.PART_MAIN);
        LVGL.barSetRange(prog, 0, 100);
        lblTime = lbl(root, 248, 358, "0:00", LVGL.FONT_MONTSERRAT_14, C_TEXT);

        /* controles */
        boton(root, 5, 386, 76, 28, "Repetir");
        boton(root, 85, 386, 76, 28, "Pausa");
        boton(root, 165, 386, 76, 28, "1x");
        boton(root, 245, 386, 70, 28, "2x");

        t = 0;
        vel = 1;
        pausa = 0;
        actualizar();
    }

    public static void tick(int h) {
        if (h != 0) {
            /* una pulsacion LVGL llega una vez por cada ancestor */
            int ahora = HW.millis();
            if (h == ultimoH && ahora - ultimoMs < 220) return;
            ultimoH = h;
            ultimoMs = ahora;
            int id = idBoton(h);
            if (id < 0) return;
            if (id == 0) {
                t = 0;
                actualizar();
            } else if (id == 1) {
                pausa = 1 - pausa;
                LVGL.labelSetText(botonLbl[1], pausa == 1 ? "Seguir" : "Pausa");
            } else if (id == 2) {
                vel = 1;
            } else if (id == 3) {
                vel = 2;
            }
            return;
        }
        if (pausa == 1 || t >= TOTAL) return;
        t += vel;
        if (t > TOTAL) t = TOTAL;
        actualizar();
    }

    public static void destroy() {
        nBot = 0;
        t = 0;
        vel = 1;
        pausa = 0;
    }
}
