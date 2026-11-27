import esp32p4.LVGL;

/**
 * GrabadoraVoz.class — replica de ui/app_grabadora-voz.c.
 *
 * Franja morada, "12 grabaciones", cronometro, 18 barras de onda, controles
 * II / [] / TAG y cuatro grabaciones con mini-barra de reproduccion.
 * tick(0) mueve la onda y el cronometro; tick(handle) alterna grabar/pausa,
 * etiqueta y reproduccion de una fila.
 */
public class GrabadoraVoz {

    static final int BG_TOP  = 0x171225;
    static final int BG_MID  = 0x121b2f;
    static final int TEXTO   = 0xeaf2ff;
    static final int MUTED   = 0x9fb3d1;
    static final int ROSA    = 0xfb7185;
    static final int ROSA2   = 0xf43f5e;
    static final int AZUL    = 0x4da3ff;
    static final int AZUL_BD = 0x93c5fd;
    static final int ITEM_BG = 0x151f30;
    static final int ITEM_BD = 0x222e41;
    static final int BTN_BG  = 0x1e2839;
    static final int BTN_BD  = 0x273349;

    static final int[] BASE = {
        12, 24, 38, 20, 46, 30, 50, 26, 40, 18, 34, 22, 46, 38, 50, 20, 30, 24
    };

    static int dot, stateL, timeL, pauseL, mainL;
    static int[] onda = new int[18];
    static int pauseBtn, mainBtn, tagBtn;
    static int[] filaH = new int[4];
    static int[] playBtn = new int[4];
    static int[] playL = new int[4];
    static int[] playBar = new int[4];
    static int[] nomL = new int[4];
    static int[] fecL = new int[4];
    static int[] durL = new int[4];
    static String[] nom = new String[4];
    static String[] fec = new String[4];
    static String[] dur = new String[4];

    static int seg, pasos, grabando, pausa, etiqueta;
    static int rnd, playIdx, playProg;

    /* Burbujeo: una pulsacion encola un evento por nivel, siempre con el
     * handle del objetivo original.  Registro el subarbol y deduplico. */
    static int[] clickH = new int[64];
    static int[] clickC = new int[64];
    static int nClick, ultimo;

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

    static int lbl(int p, int x, int y, String s, int f, int c, int w) {
        int o = LVGL.labelCreate(p);
        limpio(o);
        LVGL.objSetPos(o, x, y);
        LVGL.labelSetFont(o, f);
        LVGL.labelSetColor(o, c, LVGL.PART_MAIN);
        LVGL.labelSetText(o, s);
        if (w != 0) LVGL.objSetWidth(o, w);
        return o;
    }

    static int circulo(int p, int x, int y, int d, int c) {
        int o = caja(p, x, y, d, d, c);
        LVGL.setRadius(o, 999, LVGL.PART_MAIN);
        return o;
    }

    static String dos(int n) {
        if (n < 10) return "0" + n;
        return "" + n;
    }

    static String tiempo(int s) {
        return dos(s / 60) + ":" + dos(s % 60);
    }

    /* ---------------- estado ----------------------------------------- */

    static void pintarEstado() {
        if (etiqueta > 0) {
            LVGL.labelSetText(stateL, "Etiqueta anadida");
            LVGL.labelSetColor(stateL, 0xfcd34d, LVGL.PART_MAIN);
        } else if (grabando == 1 && pausa == 0) {
            LVGL.labelSetText(stateL, "Grabando...");
            LVGL.labelSetColor(stateL, ROSA, LVGL.PART_MAIN);
        } else if (grabando == 1) {
            LVGL.labelSetText(stateL, "En pausa");
            LVGL.labelSetColor(stateL, 0xfcd34d, LVGL.PART_MAIN);
        } else {
            LVGL.labelSetText(stateL, "Detenida");
            LVGL.labelSetColor(stateL, MUTED, LVGL.PART_MAIN);
        }
        if (grabando == 1 && pausa == 0)
            LVGL.objClearFlag(dot, LVGL.FLAG_HIDDEN);
        else
            LVGL.objAddFlag(dot, LVGL.FLAG_HIDDEN);
        LVGL.labelSetText(pauseL, pausa == 1 ? ">" : "II");
    }

    static void sensible() {
        for (int i = 0; i < 4; i++) {
            LVGL.labelSetText(nomL[i], nom[i]);
            LVGL.labelSetText(fecL[i], fec[i]);
            LVGL.labelSetText(durL[i], dur[i]);
            LVGL.setBgColor(filaH[i], i == playIdx ? 0x1b2a40 : ITEM_BG,
                            LVGL.PART_MAIN);
        }
    }

    static void animar() {
        int i;
        pasos++;
        if (pasos % 2 == 0) {
            for (i = 0; i < 18; i++) {
                rnd = rnd * 1103515245 + 12345;
                int h = BASE[i] + ((rnd >>> 17) & 7) - 4;
                if (h < 4) h = 4;
                if (h > 50) h = 50;
                LVGL.objSetHeight(onda[i], h);
                LVGL.objSetPos(onda[i], 98 + i * 7, 148 - h);
            }
        }
        if (grabando == 1 && pausa == 0 && pasos % 20 == 0) {
            seg++;
            LVGL.labelSetText(timeL, tiempo(seg));
        }
        if (playIdx >= 0 && pasos % 2 == 0) {
            playProg += 2;
            if (playProg > 100) playProg = 0;
            LVGL.objSetWidth(playBar[playIdx], 54 * playProg / 100);
            if (playProg == 0) {
                LVGL.labelSetText(playL[playIdx], ">");
                playIdx = -1;
            }
        }
        if (etiqueta > 0) {
            etiqueta--;
            if (etiqueta == 0) pintarEstado();
        }
    }

    static void principal() {
        if (grabando == 1) {
            for (int i = 3; i > 0; i--) {
                nom[i] = nom[i - 1];
                fec[i] = fec[i - 1];
                dur[i] = dur[i - 1];
            }
            nom[0] = "Nueva grabacion";
            fec[0] = "Hoy - ahora";
            dur[0] = tiempo(seg);
            sensible();
            grabando = 0;
            pausa = 0;
            seg = 0;
            LVGL.labelSetText(timeL, "00:00");
        } else {
            grabando = 1;
            pausa = 0;
            seg = 0;
            LVGL.labelSetText(timeL, "00:00");
        }
        etiqueta = 0;
        pintarEstado();
    }

    static void fila(int i) {
        if (playIdx == i) {
            LVGL.labelSetText(playL[i], ">");
            playIdx = -1;
        } else {
            if (playIdx >= 0) {
                LVGL.labelSetText(playL[playIdx], ">");
                LVGL.objSetWidth(playBar[playIdx], 18);
            }
            playIdx = i;
            playProg = 35;
            LVGL.labelSetText(playL[i], "II");
        }
        sensible();
    }

    /* ---------------- contrato --------------------------------------- */

    public static void init(int root) {
        int i;
        nClick = 0;
        ultimo = -1;
        seg = 42;
        pasos = 0;
        grabando = 1;
        pausa = 0;
        etiqueta = 0;
        rnd = 1;
        playIdx = 0;
        playProg = 35;

        nom[0] = "Nota reunion";      fec[0] = "Hoy - 09:15";       dur[0] = "01:12";
        nom[1] = "Idea proyecto";     fec[1] = "Ayer - 18:40";      dur[1] = "00:48";
        nom[2] = "Recordatorio compras"; fec[2] = "17 Nov - 12:05"; dur[2] = "00:23";
        nom[3] = "Clase guitarra";    fec[3] = "16 Nov - 20:10";    dur[3] = "03:34";

        caja(root, 0, 0, 320, 180, BG_TOP);

        int bar = caja(root, 0, 0, 320, 34, BG_TOP);
        LVGL.setBorderColor(bar, 0x202b3a, LVGL.PART_MAIN);
        LVGL.setBorderWidth(bar, 1, LVGL.PART_MAIN);
        lbl(root, 10, 9, "Grabadora de voz", LVGL.FONT_MONTSERRAT_14, TEXTO, 0);
        lbl(root, 208, 12, "12 grabaciones", LVGL.FONT_UNSCII_8, MUTED, 0);

        dot = circulo(root, 124, 43, 8, ROSA);
        stateL = lbl(root, 140, 39, "Grabando...", ROSA, LVGL.FONT_UNSCII_8, 110);
        timeL = lbl(root, 118, 56, "00:42", TEXTO, LVGL.FONT_MONTSERRAT_26, 84);

        for (i = 0; i < 18; i++)
            onda[i] = caja(root, 98 + i * 7, 148 - BASE[i], 4, BASE[i], ROSA);

        pauseBtn = circulo(root, 71, 162, 42, BTN_BG);
        LVGL.setBorderColor(pauseBtn, BTN_BD, LVGL.PART_MAIN);
        LVGL.setBorderWidth(pauseBtn, 1, LVGL.PART_MAIN);
        pauseL = lbl(pauseBtn, 0, 12, "II", TEXTO, LVGL.FONT_MONTSERRAT_14, 42);
        LVGL.objSetAlign(pauseL, LVGL.ALIGN_CENTER);
        reg(pauseBtn, 1);
        reg(pauseL, 1);

        mainBtn = circulo(root, 131, 154, 58, ROSA2);
        mainL = lbl(mainBtn, 0, 16, "[]", TEXTO, LVGL.FONT_MONTSERRAT_18, 58);
        LVGL.objSetAlign(mainL, LVGL.ALIGN_CENTER);
        reg(mainBtn, 2);
        reg(mainL, 2);

        tagBtn = circulo(root, 207, 162, 42, BTN_BG);
        LVGL.setBorderColor(tagBtn, BTN_BD, LVGL.PART_MAIN);
        LVGL.setBorderWidth(tagBtn, 1, LVGL.PART_MAIN);
        int tagL = lbl(tagBtn, 0, 12, "TAG", TEXTO, LVGL.FONT_UNSCII_8, 42);
        LVGL.objSetAlign(tagL, LVGL.ALIGN_CENTER);
        reg(tagBtn, 3);
        reg(tagL, 3);

        caja(root, 0, 221, 320, 1, 0x202b3a);
        lbl(root, 14, 228, "Reproductor / Grabaciones", LVGL.FONT_UNSCII_8, MUTED, 0);
        lbl(root, 244, 228, "Recientes", LVGL.FONT_UNSCII_8, MUTED, 0);

        for (i = 0; i < 4; i++) {
            int y = 250 + i * 55;
            int f = caja(root, 10, y, 300, 50, i == 0 ? 0x1b2a40 : ITEM_BG);
            LVGL.setRadius(f, 12, LVGL.PART_MAIN);
            LVGL.setBorderColor(f, ITEM_BD, LVGL.PART_MAIN);
            LVGL.setBorderWidth(f, 1, LVGL.PART_MAIN);
            filaH[i] = f;
            playBtn[i] = circulo(f, 8, 8, 34, i == 0 ? AZUL : 0x1d3a57);
            playL[i] = lbl(playBtn[i], 0, 10, i == 0 ? "II" : ">",
                           i == 0 ? TEXTO : AZUL_BD, LVGL.FONT_UNSCII_8, 34);
            LVGL.objSetAlign(playL[i], LVGL.ALIGN_CENTER);
            nomL[i] = lbl(f, 52, 5, nom[i], LVGL.FONT_MONTSERRAT_14, TEXTO, 0);
            fecL[i] = lbl(f, 52, 24, fec[i], LVGL.FONT_UNSCII_8, MUTED, 0);
            durL[i] = lbl(f, 248, 5, dur[i], LVGL.FONT_UNSCII_8, MUTED, 0);
            int track = caja(f, 248, 26, 54, 4, 0x202b3a);
            playBar[i] = caja(f, 248, 26, i == 0 ? 18 : 0, 4, AZUL);
            reg(f, 10 + i);
            reg(playBtn[i], 10 + i);
            reg(playL[i], 10 + i);
            reg(nomL[i], 10 + i);
            reg(fecL[i], 10 + i);
            reg(durL[i], 10 + i);
            reg(track, 10 + i);
            reg(playBar[i], 10 + i);
        }

        pintarEstado();
        sensible();
    }

    public static void tick(int h) {
        if (h == 0) { ultimo = -1; animar(); return; }
        int code = codigo(h);
        if (code < 0 || code == ultimo) return;
        ultimo = code;
        if (code == 1) {
            if (grabando == 1) {
                pausa = 1 - pausa;
                etiqueta = 0;
                pintarEstado();
            }
            return;
        }
        if (code == 2) { principal(); return; }
        if (code == 3) { etiqueta = 8; pintarEstado(); return; }
        if (code >= 10 && code < 14) fila(code - 10);
    }

    public static void destroy() {
        nClick = 0;
        ultimo = -1;
        dot = 0;
        stateL = 0;
        timeL = 0;
        pauseL = 0;
        mainL = 0;
        pauseBtn = 0;
        mainBtn = 0;
        tagBtn = 0;
        for (int i = 0; i < 18; i++) onda[i] = 0;
        for (int i = 0; i < 4; i++) {
            filaH[i] = 0;
            playBtn[i] = 0;
            playL[i] = 0;
            playBar[i] = 0;
            nomL[i] = 0;
            fecL[i] = 0;
            durL[i] = 0;
        }
        seg = 0;
        pasos = 0;
        grabando = 0;
        pausa = 0;
        etiqueta = 0;
        playIdx = -1;
        playProg = 0;
    }
}
