import esp32p4.HW;
import esp32p4.LVGL;

/**
 * SistemaSolar.class — applet del dashboard.
 *
 * Sistema solar con 8 orbitas, 8 planetas animados y ficha al tocar un
 * planeta.  Toda la animacion usa angulos enteros y una tabla de senos:
 * ni Math ni coma flotante.
 */
public class SistemaSolar {

    static final int C_BG   = 0x040914;
    static final int C_TEXT = 0xeaf2ff;
    static final int C_MUT  = 0x8ea3c8;
    static final int C_PAN  = 0x101b2f;
    static final int C_BD   = 0x24334c;

    /* seno(x * 22,5 grados) x100 */
    static final int[] SIN = {
        0, 38, 71, 92, 100, 92, 71, 38,
        0, -38, -71, -92, -100, -92, -71, -38
    };

    static final String[] NOM = {
        "Mercurio", "Venus", "Tierra", "Marte",
        "Jupiter", "Saturno", "Urano", "Neptuno"
    };
    static final String[] DAT = {
        "2440 km de radio - 88 dias",
        "6052 km de radio - 225 dias",
        "6371 km de radio - 365 dias",
        "3390 km de radio - 687 dias",
        "69911 km de radio - 11,9 anos",
        "58232 km de radio - 29,5 anos",
        "25362 km de radio - 84 anos",
        "24622 km de radio - 165 anos"
    };
    static final int[] COL = {
        0xb0a8a0, 0xe6c07a, 0x4d8fe0, 0xd9664a,
        0xd9a86c, 0xe3c98a, 0x79d6d8, 0x4a6fd8
    };
    static final int[] RAD = { 22, 36, 50, 64, 80, 96, 112, 128 };
    static final int[] VEL = { 4, 3, 3, 2, 2, 1, 1, 1 };

    static final int CX = 160;
    static final int CY = 205;

    static int[] planeta = new int[8];
    static int[] boton = new int[13];
    static int[] botonLbl = new int[13];
    static int nBot;

    static int[] ang = new int[8];
    static int mult = 1;
    static int pausa = 0;
    static int sel = -1;

    static int fichaNombre, fichaDato, fichaColor;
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

    static int boton(int p, int x, int y, int w, int h, String s, int bg) {
        int b = LVGL.btnCreate(p);
        limpio(b);
        LVGL.objSetPos(b, x, y);
        LVGL.objSetSize(b, w, h);
        LVGL.setRadius(b, 8, LVGL.PART_MAIN);
        LVGL.setBgColor(b, bg, LVGL.PART_MAIN);
        LVGL.setBgOpa(b, 255, LVGL.PART_MAIN);
        LVGL.setBorderColor(b, C_BD, LVGL.PART_MAIN);
        LVGL.setBorderWidth(b, 1, LVGL.PART_MAIN);
        int t = lbl(b, 0, 0, s, LVGL.FONT_UNSCII_8, C_TEXT);
        LVGL.objSetAlign(t, LVGL.ALIGN_CENTER);
        boton[nBot] = b;
        botonLbl[nBot] = t;
        nBot++;
        return nBot - 1;
    }

    static int idBoton(int h) {
        for (int i = 0; i < nBot; i++) {
            if (h == boton[i] || (botonLbl[i] != 0 && h == botonLbl[i])) return i;
        }
        return -1;
    }

    /* ---------------- dibujo ----------------------------------------- */

    static void pintarPlanetas() {
        for (int i = 0; i < 8; i++) {
            int j = ((ang[i] + 11) / 22) & 15;
            int k = (j + 4) & 15;
            int x = CX + RAD[i] * SIN[k] / 100;
            int y = CY + RAD[i] * SIN[j] / 100;
            int sz = 6 + i;
            LVGL.objSetPos(planeta[i], x - sz / 2, y - sz / 2);
        }
    }

    static void ficha() {
        if (sel < 0) {
            LVGL.labelSetText(fichaNombre, "Toca un planeta");
            LVGL.labelSetText(fichaDato, "Ficha del cuerpo seleccionado");
            LVGL.setBgColor(fichaColor, 0x334155, LVGL.PART_MAIN);
        } else {
            LVGL.labelSetText(fichaNombre, NOM[sel]);
            LVGL.labelSetText(fichaDato, DAT[sel]);
            LVGL.setBgColor(fichaColor, COL[sel], LVGL.PART_MAIN);
        }
    }

    static void reiniciar() {
        for (int i = 0; i < 8; i++) ang[i] = i * 41;
        mult = 1;
        pausa = 0;
        sel = -1;
        LVGL.labelSetText(botonLbl[8], "Pausa");
        ficha();
        pintarPlanetas();
    }

    /* ---------------- contrato --------------------------------------- */

    public static void init(int root) {
        caja(root, 0, 0, 320, 480, C_BG);

        lbl(root, 8, 5, "Sistema Solar", LVGL.FONT_MONTSERRAT_18, C_TEXT);
        lbl(root, 8, 28, "8 planetas - escala visual", LVGL.FONT_UNSCII_8, C_MUT);

        /* estrellas: posiciones deterministas, 40 puntos */
        for (int i = 0; i < 40; i++) {
            int x = (i * 73 + 17) % 312;
            int y = 46 + (i * 37) % 292;
            int c = (i % 5 == 0) ? 0x8ea3c8 : 0x40506c;
            caja(root, x, y, 2, 2, c);
        }

        /* 8 orbitas concentricas */
        for (int i = 0; i < 8; i++) {
            int r = RAD[i];
            int o = caja(root, CX - r, CY - r, r * 2, r * 2, C_BG);
            LVGL.setBgOpa(o, 0, LVGL.PART_MAIN);
            LVGL.setRadius(o, 999, LVGL.PART_MAIN);
            LVGL.setBorderColor(o, i == 2 ? 0x2b4a78 : 0x1b2c4d, LVGL.PART_MAIN);
            LVGL.setBorderWidth(o, 1, LVGL.PART_MAIN);
        }

        /* sol con halo */
        int halo = caja(root, CX - 22, CY - 22, 44, 44, 0xffb300);
        LVGL.setBgOpa(halo, 40, LVGL.PART_MAIN);
        caja(root, CX - 15, CY - 15, 30, 30, 0xffd54a);

        /* planetas (indices 0..7 de la tabla de botones) */
        for (int i = 0; i < 8; i++) {
            int sz = 6 + i;
            planeta[i] = caja(root, CX - sz / 2, CY - sz / 2, sz, sz, COL[i]);
            LVGL.setRadius(planeta[i], 999, LVGL.PART_MAIN);
            boton[nBot] = planeta[i];
            botonLbl[nBot] = 0;
            nBot++;
        }

        /* ficha del planeta */
        caja(root, 6, 340, 308, 56, C_PAN);
        fichaColor = caja(root, 12, 350, 12, 12, 0x334155);
        LVGL.setRadius(fichaColor, 999, LVGL.PART_MAIN);
        fichaNombre = lbl(root, 30, 346, "Toca un planeta", LVGL.FONT_MONTSERRAT_14, C_TEXT);
        fichaDato = lbl(root, 30, 369, "Ficha del cuerpo seleccionado", LVGL.FONT_UNSCII_8, C_MUT);
        LVGL.objSetWidth(fichaDato, 276);

        /* controles: Pausa, 1x, 10x, 60x y Reiniciar */
        boton(root, 5, 402, 76, 28, "Pausa", 0x1b2a42);
        boton(root, 85, 402, 76, 28, "1x", 0x1b2a42);
        boton(root, 165, 402, 76, 28, "10x", 0x1b2a42);
        boton(root, 245, 402, 70, 28, "60x", 0x1b2a42);
        boton(root, 5, 436, 310, 28, "Reiniciar", 0x1b2a42);

        for (int i = 0; i < 8; i++) ang[i] = i * 41;
        ficha();
        pintarPlanetas();
    }

    public static void tick(int h) {
        if (h != 0) {
            /* LVGL reparte el CLICKED a cada ancestor: una sola pulsacion. */
            int ahora = HW.millis();
            if (h == ultimoH && ahora - ultimoMs < 220) return;
            ultimoH = h;
            ultimoMs = ahora;
            int id = idBoton(h);
            if (id < 0) return;
            if (id < 8) {
                sel = id;
                ficha();
            } else if (id == 8) {
                pausa = 1 - pausa;
                LVGL.labelSetText(botonLbl[8], pausa == 1 ? "Reanudar" : "Pausa");
            } else if (id == 9) {
                mult = 1;
            } else if (id == 10) {
                mult = 10;
            } else if (id == 11) {
                mult = 60;
            } else if (id == 12) {
                reiniciar();
            }
            return;
        }
        if (pausa == 1) return;
        for (int i = 0; i < 8; i++) {
            ang[i] = (ang[i] + VEL[i] * mult) % 360;
        }
        pintarPlanetas();
    }

    public static void destroy() {
        nBot = 0;
        pausa = 0;
        mult = 1;
        sel = -1;
    }
}
