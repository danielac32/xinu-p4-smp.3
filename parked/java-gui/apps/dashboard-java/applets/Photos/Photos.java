import esp32p4.LVGL;

/**
 * Photos.class — replica de ui/app_photos.c.
 *
 * Banner "Fotos / 1,248 elementos", pildoras Fotos/Albumes/Buscar, rejilla
 * 3x3 de miniaturas con degradados simulados, tres albumes, pie y visor a
 * pantalla completa con < / X / >.  tick(handle) abre el visor, cambia de
 * foto, cierra y cambia de pestaña.
 */
public class Photos {

    static final int C_TOP   = 0x121b2f;
    static final int C_BOT   = 0x0b1220;
    static final int C_TEXTO = 0xeaf2ff;
    static final int C_MUTED = 0x9fb3d1;
    static final int C_PINK  = 0xec4899;
    static final int C_PINKT = 0xfbcfe8;
    static final int C_TARJ  = 0x192334;
    static final int C_TARJB = 0x263246;
    static final int C_FONDO = 0x070b14;

    /* pares de color de .p1..p9 del HTML (dos arrays paralelos: solo int[]) */
    static int[] fc1 = {
        0x38bdf8, 0x4ade80, 0xfb923c, 0xa78bfa, 0xf472b6,
        0xfacc15, 0x22d3ee, 0x94a3b8, 0x34d399
    };
    static int[] fc2 = {
        0x1d4ed8, 0x166534, 0xbe123c, 0x4338ca, 0x831843,
        0xa16207, 0x155e75, 0x334155, 0x065f46
    };
    static int[] pc1 = { 0x60a5fa, 0x34d399, 0xfb923c };
    static int[] pc2 = { 0xa78bfa, 0x22d3ee, 0xfb7185 };

    static int[] tabs = new int[3];
    static int[] tabL = new int[3];
    static int[] cells = new int[9];
    static int[] cellStripe = new int[9];
    static int secA, secB;
    static int viewer, viewerImg, viewerStripe, viewerL;
    static int prevBtn, closeBtn, nextBtn;

    static int indice, activa, abierto;

    /* Burbujeo: el nativo encola un evento por nivel; registro el subarbol
     * clicable y descarto los duplicados consecutivos. */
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

    /* Degradado aproximado: cuatro bandas del segundo color con opacidad
     * creciente sobre la base del primero (no hay API de gradiente en Java). */
    static int bandas(int base, int w, int h, int c2, int code) {
        int last = 0;
        for (int k = 0; k < 4; k++) {
            int s = caja(base, k * w / 4, 0, w / 4, h, c2);
            LVGL.setBgOpa(s, 40 + k * 55, LVGL.PART_MAIN);
            reg(s, code);
            last = s;
        }
        return last;
    }

    static void seccion(int root, int y, String a, String b, int guardar) {
        int s = caja(root, 12, y, 296, 12, 0x000000);
        LVGL.setBgOpa(s, 0, LVGL.PART_MAIN);
        int ia = lbl(s, 0, 0, a, LVGL.FONT_UNSCII_8, C_MUTED, 0);
        int ib = lbl(s, 200, 0, b, LVGL.FONT_UNSCII_8, C_MUTED, 0);
        LVGL.objSetWidth(ib, 96);
        LVGL.objSetAlign(ib, LVGL.ALIGN_RIGHT_MID);
        if (guardar != 0) { secA = ia; secB = ib; }
    }

    /* ---------------- logica ----------------------------------------- */

    static void mostrar(int n) {
        if (n < 0) n = 8;
        if (n > 8) n = 0;
        indice = n;
        LVGL.setBgColor(viewerImg, fc1[n], LVGL.PART_MAIN);
        LVGL.setBgColor(viewerStripe, fc2[n], LVGL.PART_MAIN);
        LVGL.labelSetText(viewerL, "FOTO " + (n + 1) + " DE 9");
    }

    static void abrir(int n) {
        if (abierto == 0) {
            /* el visor se creo el ultimo: ya esta por encima del resto */
            LVGL.objClearFlag(viewer, LVGL.FLAG_HIDDEN);
            abierto = 1;
        }
        mostrar(n);
    }

    static void cerrar() {
        abierto = 0;
        LVGL.objAddFlag(viewer, LVGL.FLAG_HIDDEN);
    }

    static void tab(int n) {
        int i;
        activa = n;
        for (i = 0; i < 3; i++) {
            if (i == n) {
                LVGL.setBgColor(tabs[i], 0x46243a, LVGL.PART_MAIN);
                LVGL.setBgOpa(tabs[i], 255, LVGL.PART_MAIN);
                LVGL.setBorderColor(tabs[i], C_PINK, LVGL.PART_MAIN);
                LVGL.setBorderWidth(tabs[i], 1, LVGL.PART_MAIN);
                LVGL.labelSetColor(tabL[i], C_PINKT, LVGL.PART_MAIN);
            } else {
                LVGL.setBgColor(tabs[i], 0x222e40, LVGL.PART_MAIN);
                LVGL.setBgOpa(tabs[i], 200, LVGL.PART_MAIN);
                LVGL.setBorderWidth(tabs[i], 0, LVGL.PART_MAIN);
                LVGL.labelSetColor(tabL[i], C_MUTED, LVGL.PART_MAIN);
            }
        }
        if (n == 0) {
            LVGL.labelSetText(secA, "Hoy");
            LVGL.labelSetText(secB, "9 fotos");
        } else if (n == 1) {
            LVGL.labelSetText(secA, "Albumes");
            LVGL.labelSetText(secB, "3 elementos");
        } else {
            LVGL.labelSetText(secA, "Buscar");
            LVGL.labelSetText(secB, "todos");
        }
    }

    /* ---------------- contrato --------------------------------------- */

    public static void init(int root) {
        int i;
        String[] nombres = { "Fotos", "Albumes", "Buscar" };
        String[] albumN = { "Camara", "Capturas", "Favoritos" };
        String[] albumD = { "Ultima: Hoy 09:12", "Ultima: Ayer", "Seleccionados" };
        String[] albumC = { "842", "126", "48" };

        nClick = 0;
        ultimo = -1;
        indice = 0;
        activa = 0;
        abierto = 0;

        int bar = caja(root, 0, 0, 320, 34, C_TOP);
        LVGL.setBgOpa(bar, 200, LVGL.PART_MAIN);
        LVGL.setBorderColor(bar, 0x2a3344, LVGL.PART_MAIN);
        LVGL.setBorderWidth(bar, 1, LVGL.PART_MAIN);
        lbl(root, 10, 9, "Fotos", LVGL.FONT_MONTSERRAT_14, C_TEXTO, 0);
        lbl(root, 205, 11, "1,248 elementos", LVGL.FONT_UNSCII_8, C_MUTED, 0);

        for (i = 0; i < 3; i++) {
            int b = LVGL.btnCreate(root);
            limpio(b);
            LVGL.objSetPos(b, 10 + i * 74, 40);
            LVGL.objSetSize(b, 68, 26);
            LVGL.setRadius(b, 999, LVGL.PART_MAIN);
            LVGL.setBgColor(b, 0x222e40, LVGL.PART_MAIN);
            LVGL.setBgOpa(b, 200, LVGL.PART_MAIN);
            tabs[i] = b;
            tabL[i] = lbl(b, 0, 7, nombres[i], LVGL.FONT_UNSCII_8, C_MUTED, 68);
            LVGL.objSetAlign(tabL[i], LVGL.ALIGN_CENTER);
            reg(b, 1 + i);
            reg(tabL[i], 1 + i);
        }

        seccion(root, 70, "Hoy", "9 fotos", 1);

        for (i = 0; i < 9; i++) {
            int col = i % 3, fil = i / 3;
            int c = LVGL.btnCreate(root);
            limpio(c);
            LVGL.objSetPos(c, 32 + col * 88, 88 + fil * 86);
            LVGL.objSetSize(c, 80, 80);
            LVGL.setRadius(c, 8, LVGL.PART_MAIN);
            LVGL.setBgColor(c, fc1[i], LVGL.PART_MAIN);
            LVGL.setBgOpa(c, 255, LVGL.PART_MAIN);
            cells[i] = c;
            cellStripe[i] = bandas(c, 80, 80, fc2[i], 10 + i);
            reg(c, 10 + i);
            /* las bandas quedan registradas por bandas() con el mismo codigo */
            if (i == 2) reg(lbl(c, 52, 64, "HDR", LVGL.FONT_UNSCII_8, C_TEXTO, 0), 10 + i);
            if (i == 7) reg(lbl(c, 58, 62, ">", LVGL.FONT_MONTSERRAT_14, C_TEXTO, 0), 10 + i);
        }

        seccion(root, 344, "Albumes", "Ver todo", 0);
        for (i = 0; i < 3; i++) {
            int a = caja(root, 10, 356 + i * 46, 300, 42, C_TARJ);
            LVGL.setRadius(a, 12, LVGL.PART_MAIN);
            LVGL.setBorderColor(a, C_TARJB, LVGL.PART_MAIN);
            LVGL.setBorderWidth(a, 1, LVGL.PART_MAIN);
            int cover = caja(a, 8, 4, 34, 34, pc1[i]);
            LVGL.setRadius(cover, 10, LVGL.PART_MAIN);
            bandas(cover, 34, 34, pc2[i], -1);
            lbl(a, 50, 4, albumN[i], LVGL.FONT_MONTSERRAT_14, C_TEXTO, 0);
            lbl(a, 50, 22, albumD[i], LVGL.FONT_UNSCII_8, C_MUTED, 0);
            int num = lbl(a, 250, 15, albumC[i], LVGL.FONT_UNSCII_8, C_MUTED, 42);
            LVGL.objSetAlign(num, LVGL.ALIGN_RIGHT_MID);
        }

        int foot = caja(root, 0, 450, 320, 30, C_BOT);
        LVGL.setBgOpa(foot, 225, LVGL.PART_MAIN);
        int fl = lbl(foot, 0, 9, "Fotos       Albumes       Para ti",
                     LVGL.FONT_UNSCII_8, C_MUTED, 320);
        LVGL.objSetAlign(fl, LVGL.ALIGN_CENTER);

        /* visor: se crea oculto y se reutiliza en cada apertura */
        viewer = caja(root, 0, 0, 320, 480, C_FONDO);
        viewerImg = caja(viewer, 20, 46, 280, 280, fc1[0]);
        LVGL.setRadius(viewerImg, 16, LVGL.PART_MAIN);
        viewerStripe = bandas(viewerImg, 280, 280, fc2[0], -1);
        viewerL = lbl(viewer, 116, 340, "FOTO 1 DE 9",
                      LVGL.FONT_MONTSERRAT_14, C_TEXTO, 88);

        prevBtn = LVGL.btnCreate(viewer);
        limpio(prevBtn);
        LVGL.objSetPos(prevBtn, 30, 388);
        LVGL.objSetSize(prevBtn, 74, 44);
        LVGL.setRadius(prevBtn, 12, LVGL.PART_MAIN);
        LVGL.setBgColor(prevBtn, 0x222e40, LVGL.PART_MAIN);
        int pl = lbl(prevBtn, 0, 12, "<", LVGL.FONT_MONTSERRAT_18, C_TEXTO, 74);
        LVGL.objSetAlign(pl, LVGL.ALIGN_CENTER);
        reg(prevBtn, 20);
        reg(pl, 20);

        closeBtn = LVGL.btnCreate(viewer);
        limpio(closeBtn);
        LVGL.objSetPos(closeBtn, 123, 388);
        LVGL.objSetSize(closeBtn, 74, 44);
        LVGL.setRadius(closeBtn, 12, LVGL.PART_MAIN);
        LVGL.setBgColor(closeBtn, 0x3a2231, LVGL.PART_MAIN);
        int xl = lbl(closeBtn, 0, 12, "X", LVGL.FONT_MONTSERRAT_18, C_PINKT, 74);
        LVGL.objSetAlign(xl, LVGL.ALIGN_CENTER);
        reg(closeBtn, 21);
        reg(xl, 21);

        nextBtn = LVGL.btnCreate(viewer);
        limpio(nextBtn);
        LVGL.objSetPos(nextBtn, 216, 388);
        LVGL.objSetSize(nextBtn, 74, 44);
        LVGL.setRadius(nextBtn, 12, LVGL.PART_MAIN);
        LVGL.setBgColor(nextBtn, 0x222e40, LVGL.PART_MAIN);
        int nl = lbl(nextBtn, 0, 12, ">", LVGL.FONT_MONTSERRAT_18, C_TEXTO, 74);
        LVGL.objSetAlign(nl, LVGL.ALIGN_CENTER);
        reg(nextBtn, 22);
        reg(nl, 22);

        lbl(viewer, 107, 450, "SWIPE PARA PASAR FOTO",
            LVGL.FONT_UNSCII_8, C_MUTED, 106);

        LVGL.objAddFlag(viewer, LVGL.FLAG_HIDDEN);
        tab(0);
    }

    public static void tick(int h) {
        if (h == 0) { ultimo = -1; return; }
        int code = codigo(h);
        if (code < 0 || code == ultimo) return;
        ultimo = code;
        if (abierto != 0) {
            if (code == 20) mostrar(indice - 1);
            else if (code == 21) cerrar();
            else if (code == 22) mostrar(indice + 1);
            return;
        }
        if (code >= 1 && code <= 3) { tab(code - 1); return; }
        if (code >= 10 && code < 19) abrir(code - 10);
    }

    public static void destroy() {
        nClick = 0;
        ultimo = -1;
        indice = 0;
        activa = 0;
        abierto = 0;
        for (int i = 0; i < 3; i++) { tabs[i] = 0; tabL[i] = 0; }
        for (int i = 0; i < 9; i++) { cells[i] = 0; cellStripe[i] = 0; }
        secA = 0;
        secB = 0;
        viewer = 0;
        viewerImg = 0;
        viewerStripe = 0;
        viewerL = 0;
        prevBtn = 0;
        closeBtn = 0;
        nextBtn = 0;
    }
}
