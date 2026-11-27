import esp32p4.LVGL;

/**
 * ReproductorMusica.class — replica de ui/app_reproductor-musica.c.
 *
 * Banner "Musica / Biblioteca - 128 canciones", caratula, titulo "Lofi
 * Focus Mix", artista, badge "ALTA CALIDAD", progreso 01:23/03:02,
 * controles SHF/<</||/>>/RPT y cinco filas de canciones.
 * tick(0) avanza el progreso; tick(handle) selecciona cancion y controles.
 */
public class ReproductorMusica {

    static final int C_TOP    = 0x1a1033;
    static final int C_BOT    = 0x0b1220;
    static final int C_MID    = 0x121b2f;
    static final int C_LINE   = 0x2a3344;
    static final int C_TEXTO  = 0xeaf2ff;
    static final int C_MUTED  = 0x9fb3d1;
    static final int C_VERDE  = 0x6ee7b7;
    static final int C_VERDEB = 0x1d3b33;
    static final int C_MORADO = 0x8b5cf6;
    static final int C_PINK   = 0xec4899;
    static final int C_ACTB   = 0x2c1e48;
    static final int C_ACTBD  = 0x59418c;
    static final int C_FILAB  = 0x1a2434;
    static final int C_FILABD = 0x283347;
    static final int C_LILA   = 0xa78bfa;
    static final int C_BOTON  = 0x222e40;
    static final int C_BOTONON= 0x4c1d95;

    static String[] CANCION = {
        "Lofi Focus Mix", "Midnight Drive", "Soft Piano", "Ocean Breeze", "Energy Boost"
    };
    static String[] AUTOR = {
        "Chill Beats", "Neon Waves", "Relax Studio", "Ambient Lab", "Run Track"
    };
    static int[] DUR = { 182, 250, 178, 224, 201 };
    static String[] INICIAL = { "M", "G", "P", "O", "E" };
    static int[] TH1 = { 0x334155, 0x334155, 0x475569, 0x1e3a5f, 0x78350f };
    static int[] TH2 = { 0x475569, 0x475569, 0x64748b, 0x0e7490, 0xb45309 };

    static int titulo, artista, tiempo, relleno, playL;
    static int shuffleBtn, repeatBtn, ultimaEtiqueta;
    static int[] filaH = new int[5];
    static int actual, pos, sonando, aleatorio, repetir, pasos;

    /* Burbujeo: registro el subarbol clicable y deduplico. */
    static int[] clickH = new int[80];
    static int[] clickC = new int[80];
    static int nClick, ultimo;

    static void reg(int h, int code) {
        if (h != 0 && nClick < 80) {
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

    static String dos(int n) {
        if (n < 10) return "0" + n;
        return "" + n;
    }

    static String mmss(int s) {
        return dos(s / 60) + ":" + dos(s % 60);
    }

    static int circulo(int p, int x, int y, int size, int bg,
                       String txt, int code) {
        int b = LVGL.btnCreate(p);
        limpio(b);
        LVGL.objSetPos(b, x, y);
        LVGL.objSetSize(b, size, size);
        LVGL.setRadius(b, 999, LVGL.PART_MAIN);
        LVGL.setBgColor(b, bg, LVGL.PART_MAIN);
        LVGL.setBgOpa(b, 255, LVGL.PART_MAIN);
        int l = lbl(b, 0, 0, txt, LVGL.FONT_MONTSERRAT_14, C_TEXTO, size);
        LVGL.objSetAlign(l, LVGL.ALIGN_CENTER);
        reg(b, code);
        reg(l, code);
        ultimaEtiqueta = l;
        return b;
    }

    /* ---------------- logica ----------------------------------------- */

    static void progreso() {
        LVGL.labelSetText(tiempo, mmss(pos));
        LVGL.objSetWidth(relleno, (288 * pos) / DUR[actual]);
    }

    static void seleccionar(int n) {
        if (n < 0) n = 4;
        if (n > 4) n = 0;
        actual = n;
        pos = 83;
        sonando = 1;
        LVGL.labelSetText(titulo, CANCION[n]);
        LVGL.labelSetText(artista, AUTOR[n]);
        LVGL.labelSetText(playL, "||");
        for (int i = 0; i < 5; i++) {
            LVGL.setBgColor(filaH[i], i == n ? C_ACTB : C_FILAB, LVGL.PART_MAIN);
            LVGL.setBorderColor(filaH[i], i == n ? C_ACTBD : C_FILABD,
                                LVGL.PART_MAIN);
        }
        progreso();
    }

    static void avanzar() {
        if (sonando == 0) return;
        pos++;
        if (pos >= DUR[actual]) {
            if (repetir == 1) pos = 0;
            else { seleccionar(actual + 1); return; }
        }
        progreso();
    }

    /* ---------------- contrato --------------------------------------- */

    public static void init(int root) {
        int i;
        nClick = 0;
        ultimo = -1;
        actual = 0;
        pos = 83;
        sonando = 1;
        aleatorio = 0;
        repetir = 0;
        pasos = 0;

        int bar = caja(root, 0, 0, 320, 34, C_MID);
        LVGL.setBgOpa(bar, 200, LVGL.PART_MAIN);
        LVGL.setBorderColor(bar, C_LINE, LVGL.PART_MAIN);
        LVGL.setBorderWidth(bar, 1, LVGL.PART_MAIN);
        lbl(root, 10, 9, "Musica", LVGL.FONT_MONTSERRAT_14, C_TEXTO, 0);
        lbl(root, 176, 11, "Biblioteca - 128 canciones",
            LVGL.FONT_UNSCII_8, C_MUTED, 0);

        /* caratula con tres notas dibujadas */
        int cover = caja(root, 14, 46, 84, 84, C_MORADO);
        LVGL.setRadius(cover, 16, LVGL.PART_MAIN);
        int[] nx = { 44, 30, 50 };
        int[] ny = { 20, 50, 20 };
        int[] nw = { 6, 20, 12 };
        int[] nh = { 38, 14, 7 };
        for (i = 0; i < 3; i++) {
            int nota = caja(cover, nx[i], ny[i], nw[i], nh[i], 0xffffff);
            LVGL.setRadius(nota, i == 0 ? 3 : 8, LVGL.PART_MAIN);
        }

        titulo = lbl(root, 110, 50, CANCION[0], LVGL.FONT_MONTSERRAT_14,
                     C_TEXTO, 0);
        artista = lbl(root, 110, 72, "Chill Beats - Album Daily Focus",
                      LVGL.FONT_UNSCII_8, C_MUTED, 0);
        int badge = caja(root, 110, 92, 88, 16, C_VERDEB);
        LVGL.setRadius(badge, 999, LVGL.PART_MAIN);
        int bl = lbl(badge, 0, 3, "ALTA CALIDAD", LVGL.FONT_UNSCII_8, C_VERDE, 88);
        LVGL.objSetAlign(bl, LVGL.ALIGN_CENTER);

        tiempo = lbl(root, 14, 138, "01:23", LVGL.FONT_UNSCII_8, C_MUTED, 0);
        lbl(root, 260, 138, "03:02", LVGL.FONT_UNSCII_8, C_MUTED, 0);
        int track = caja(root, 14, 154, 288, 5, 0x243144);
        LVGL.setRadius(track, 999, LVGL.PART_MAIN);
        relleno = caja(track, 0, 0, 121, 5, C_MORADO);
        LVGL.setRadius(relleno, 999, LVGL.PART_MAIN);
        LVGL.setBgColor(relleno, C_PINK, LVGL.PART_MAIN);
        LVGL.setBgOpa(relleno, 200, LVGL.PART_MAIN);

        shuffleBtn = circulo(root, 33, 170, 34, C_BOTON, "SHF", 1);
        circulo(root, 85, 170, 34, C_BOTON, "<<", 2);
        circulo(root, 137, 164, 46, 0x6366f1, "||", 3);
        playL = ultimaEtiqueta;
        circulo(root, 189, 170, 34, C_BOTON, ">>", 4);
        repeatBtn = circulo(root, 241, 170, 34, C_BOTON, "RPT", 5);

        int head = caja(root, 0, 216, 320, 24, 0x000000);
        LVGL.setBgOpa(head, 0, LVGL.PART_MAIN);
        LVGL.setBorderColor(head, C_LINE, LVGL.PART_MAIN);
        LVGL.setBorderWidth(head, 1, LVGL.PART_MAIN);
        lbl(root, 14, 6, "Lista de canciones", LVGL.FONT_UNSCII_8, C_MUTED, 0);
        int hr = lbl(root, 175, 6, "Reproduciendo ahora",
                     LVGL.FONT_UNSCII_8, C_MUTED, 130);
        LVGL.objSetAlign(hr, LVGL.ALIGN_RIGHT_MID);

        for (i = 0; i < 5; i++) {
            int r = LVGL.btnCreate(root);
            limpio(r);
            LVGL.objSetPos(r, 8, 242 + i * 45);
            LVGL.objSetSize(r, 304, 42);
            LVGL.setRadius(r, 10, LVGL.PART_MAIN);
            LVGL.setBgColor(r, C_FILAB, LVGL.PART_MAIN);
            LVGL.setBorderColor(r, C_FILABD, LVGL.PART_MAIN);
            LVGL.setBorderWidth(r, 1, LVGL.PART_MAIN);
            filaH[i] = r;
            reg(r, 10 + i);

            int th = caja(r, 6, 4, 34, 34, TH1[i]);
            LVGL.setRadius(th, 8, LVGL.PART_MAIN);
            reg(th, 10 + i);
            int s = caja(th, 17, 0, 17, 34, TH2[i]);
            LVGL.setBgOpa(s, 180, LVGL.PART_MAIN);
            reg(s, 10 + i);
            int ini = lbl(th, 0, 9, INICIAL[i], LVGL.FONT_MONTSERRAT_14,
                          C_TEXTO, 34);
            LVGL.objSetAlign(ini, LVGL.ALIGN_CENTER);
            reg(ini, 10 + i);
            reg(lbl(r, 48, 4, CANCION[i], LVGL.FONT_MONTSERRAT_14,
                    C_TEXTO, 0), 10 + i);
            reg(lbl(r, 48, 23, AUTOR[i], LVGL.FONT_UNSCII_8, C_MUTED, 0), 10 + i);
            reg(lbl(r, 258, 15, mmss(DUR[i]), LVGL.FONT_UNSCII_8,
                    C_MUTED, 44), 10 + i);
        }

        /* ecualizador decorativo sobre la fila activa */
        int eq = caja(root, 272, 254, 16, 14, 0x000000);
        LVGL.setBgOpa(eq, 0, LVGL.PART_MAIN);
        int[] alt = { 6, 12, 8 };
        for (i = 0; i < 3; i++) {
            int b = caja(eq, i * 5, 12 - alt[i], 3, alt[i], C_LILA);
            LVGL.setRadius(b, 2, LVGL.PART_MAIN);
        }

        seleccionar(0);
    }

    public static void tick(int h) {
        if (h == 0) {
            ultimo = -1;
            pasos++;
            if (pasos % 20 == 0) avanzar();
            return;
        }
        int code = codigo(h);
        if (code < 0 || code == ultimo) return;
        ultimo = code;
        if (code == 1) {
            aleatorio = 1 - aleatorio;
            LVGL.setBgColor(shuffleBtn, aleatorio == 1 ? C_BOTONON : C_BOTON,
                            LVGL.PART_MAIN);
            return;
        }
        if (code == 2) { seleccionar(actual - 1); return; }
        if (code == 3) {
            sonando = 1 - sonando;
            LVGL.labelSetText(playL, sonando == 1 ? "||" : ">");
            return;
        }
        if (code == 4) { seleccionar(actual + 1); return; }
        if (code == 5) {
            repetir = 1 - repetir;
            LVGL.setBgColor(repeatBtn, repetir == 1 ? C_BOTONON : C_BOTON,
                            LVGL.PART_MAIN);
            return;
        }
        if (code >= 10 && code < 15) seleccionar(code - 10);
    }

    public static void destroy() {
        nClick = 0;
        ultimo = -1;
        titulo = 0;
        artista = 0;
        tiempo = 0;
        relleno = 0;
        playL = 0;
        shuffleBtn = 0;
        repeatBtn = 0;
        for (int i = 0; i < 5; i++) filaH[i] = 0;
        actual = 0;
        pos = 0;
        sonando = 0;
        aleatorio = 0;
        repetir = 0;
        pasos = 0;
    }
}
