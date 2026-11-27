import esp32p4.HW;
import esp32p4.LVGL;

/**
 * TasasCambio.class — applet del dashboard.
 *
 * Estilo Binance: cuatro tarjetas con tasas iniciales y una calculadora
 * que convierte entre la divisa elegida y VES.  Sin HTTP: los cambios se
 * simulan con enteros (centavos por unidad).
 */
public class TasasCambio {

    static final int C_BG   = 0x0b1018;
    static final int C_PAN  = 0x121a26;
    static final int C_BD   = 0x26344c;
    static final int C_TEXT = 0xeaf2ff;
    static final int C_MUT  = 0x8ea3c8;
    static final int C_YEL  = 0xf0b90b;
    static final int C_GRN  = 0x38d39f;

    static final String[] DIV = { "USD", "EUR", "USDT" };
    static final int[] RATE = { 3650, 3980, 3620 };
    static final int[] MONTOS = { 2517, 5000, 10000, 25000 };
    static final String[] CAMBIO = { "+1,24%", "+0,86%", "+1,24%", "-0,32%" };

    static int[] boton = new int[3];
    static int[] botonLbl = new int[3];
    static int nBot;
    static int dir, div, montoIdx, lblResultado;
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
        LVGL.setBgColor(b, 0x1c2738, LVGL.PART_MAIN);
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

    /** Formatea centavos como "ent,dec" sin coma flotante. */
    static String fmt(int c) {
        int e = c / 100;
        int d = c % 100;
        if (d < 10) return "" + e + ",0" + d;
        return "" + e + "," + d;
    }

    static void actualizar() {
        int monto = MONTOS[montoIdx];
        int res;
        if (dir == 0) {
            res = monto * RATE[div] / 100;
            LVGL.labelSetText(lblResultado, "Bs " + fmt(res));
        } else {
            res = monto * 100 / RATE[div];
            LVGL.labelSetText(lblResultado, fmt(res) + " " + DIV[div]);
        }
        if (dir == 0) {
            LVGL.labelSetText(botonLbl[0], "VES -> " + DIV[div]);
        } else {
            LVGL.labelSetText(botonLbl[0], DIV[div] + " -> VES");
        }
        LVGL.labelSetText(botonLbl[1], "Divisa: " + DIV[div]);
        LVGL.labelSetText(botonLbl[2], "Monto: " + fmt(monto));
    }

    /* ---------------- contrato --------------------------------------- */

    public static void init(int root) {
        caja(root, 0, 0, 320, 480, C_BG);

        /* cabecera */
        caja(root, 0, 0, 320, 52, 0x0e1117);
        caja(root, 286, 12, 26, 26, C_YEL);
        lbl(root, 292, 15, "B", LVGL.FONT_MONTSERRAT_18, 0x0e1117);
        lbl(root, 10, 5, "BINANCE", LVGL.FONT_MONTSERRAT_18, C_YEL);
        lbl(root, 10, 31, "TASAS DE CAMBIO", LVGL.FONT_UNSCII_8, C_MUT);

        /* cuatro tarjetas */
        for (int i = 0; i < 4; i++) {
            int col = i % 2;
            int row = i / 2;
            int x = 6 + col * 158;
            int y = 62 + row * 86;
            caja(root, x, y, 150, 78, C_PAN);
            int d = 0;
            if (i == 1) d = 1;
            else if (i == 3) d = 2;
            lbl(root, x + 8, y + 5, DIV[d] + " / VES", LVGL.FONT_MONTSERRAT_14, C_TEXT);
            lbl(root, x + 8, y + 28, "1 " + DIV[d] + " = " + fmt(RATE[d]) + " Bs",
                LVGL.FONT_MONTSERRAT_14, C_YEL);
            lbl(root, x + 8, y + 55, CAMBIO[i] + " hoy", LVGL.FONT_UNSCII_8, C_GRN);
        }

        /* calculadora */
        caja(root, 6, 240, 308, 186, C_PAN);
        lbl(root, 14, 246, "CALCULADORA", LVGL.FONT_MONTSERRAT_14, C_TEXT);
        lbl(root, 14, 274, "Direccion", LVGL.FONT_UNSCII_8, C_MUT);
        lbl(root, 14, 296, "Divisa", LVGL.FONT_UNSCII_8, C_MUT);
        lbl(root, 14, 318, "Monto", LVGL.FONT_UNSCII_8, C_MUT);
        lbl(root, 14, 356, "RESULTADO", LVGL.FONT_UNSCII_8, C_MUT);
        lblResultado = lbl(root, 14, 374, "Bs 918,70", LVGL.FONT_MONTSERRAT_26, C_YEL);

        boton(root, 5, 438, 100, 30, "VES -> USD");
        boton(root, 110, 438, 100, 30, "Divisa: USD");
        boton(root, 215, 438, 100, 30, "Monto: 25,17");

        dir = 0;
        div = 0;
        montoIdx = 0;
        actualizar();
    }

    public static void tick(int h) {
        if (h == 0) return;
        /* una pulsacion LVGL llega una vez por cada ancestor */
        int ahora = HW.millis();
        if (h == ultimoH && ahora - ultimoMs < 220) return;
        ultimoH = h;
        ultimoMs = ahora;
        int id = idBoton(h);
        if (id < 0) return;
        if (id == 0) {
            dir = 1 - dir;
        } else if (id == 1) {
            div++;
            if (div > 2) div = 0;
        } else if (id == 2) {
            montoIdx++;
            if (montoIdx >= MONTOS.length) montoIdx = 0;
        }
        actualizar();
    }

    public static void destroy() {
        nBot = 0;
        dir = 0;
        div = 0;
        montoIdx = 0;
    }
}
