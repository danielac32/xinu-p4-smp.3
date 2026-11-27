import esp32p4.LVGL;
import esp32p4.IO;

/**
 * App2048 — tablero 4x4 con fichas, puntos y D-pad.
 * El dashboard crea el root y llama a init(root), tick(handle) y destroy().
 */
public class App2048 {

    static final int BG      = 0x0b1220;
    static final int PANEL   = 0x1a2740;
    static final int TEXT    = 0xeaf2ff;
    static final int MUTED   = 0x9fb3d1;
    static final int YELLOW  = 0xfacc15;

    static int[] tablero = new int[16];
    static int[] guardar = new int[16];
    static int[] cajaFicha = new int[16];
    static int[] lblFicha  = new int[16];
    static int[] flecha    = new int[4];

    static int pts, best;
    static int lblPts, lblBest, msg;
    static int btnNueva, btnDeshacer;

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
        LVGL.setBgColor(b, PANEL, LVGL.PART_MAIN);
        LVGL.setBorderColor(b, 0x2a3a55, LVGL.PART_MAIN);
        LVGL.setBorderWidth(b, 1, LVGL.PART_MAIN);
        int t = lbl(b, 0, 0, s, LVGL.FONT_MONTSERRAT_14, TEXT);
        LVGL.objSetAlign(t, LVGL.ALIGN_CENTER);
        return b;
    }

    static int colorFicha(int v) {
        if (v == 0) return 0x232c3d;
        if (v == 2)  return 0xeee4da;
        if (v == 4)  return 0xede0c8;
        if (v == 8)  return 0xf2b179;
        if (v == 16) return 0xf59563;
        if (v == 32) return 0xf67c5f;
        if (v == 64) return 0xf65e3b;
        if (v == 128) return 0xedcf72;
        if (v == 256) return 0xedcc61;
        if (v == 512) return 0xedc850;
        if (v == 1024) return 0xedc53f;
        return 0xedc22e;
    }

    static String textoFicha(int v) {
        if (v == 0) return "";
        return "" + v;
    }

    static void pintar() {
        int i;
        for (i = 0; i < 16; i++) {
            int v = tablero[i];
            LVGL.setBgColor(cajaFicha[i], colorFicha(v), LVGL.PART_MAIN);
            LVGL.labelSetText(lblFicha[i], textoFicha(v));
            LVGL.labelSetColor(lblFicha[i], v >= 8 ? 0xf9f6f2 : 0x776e65, LVGL.PART_MAIN);
        }
        LVGL.labelSetText(lblPts, "PUNTOS\n" + pts);
        LVGL.labelSetText(lblBest, "MEJOR\n" + best);
    }

    static void inicializar() {
        tablero[0]=2;    tablero[1]=4;    tablero[2]=8;    tablero[3]=16;
        tablero[4]=32;   tablero[5]=64;   tablero[6]=128;  tablero[7]=256;
        tablero[8]=512;  tablero[9]=1024; tablero[10]=2;   tablero[11]=4;
        tablero[12]=8;   tablero[13]=16;  tablero[14]=32;  tablero[15]=0;
        pts = 8640;
        best = 12480;
    }

    /** dir: 0 izquierda, 1 arriba, 2 abajo, 3 derecha. */
    static void mover(int dir) {
        int[] nb = new int[16];
        int[] vals = new int[4];
        int line, k, idx, v, cnt, cambio;
        for (line = 0; line < 4; line++) {
            cnt = 0;
            for (k = 0; k < 4; k++) {
                if (dir == 0) idx = line * 4 + k;
                else if (dir == 3) idx = line * 4 + 3 - k;
                else if (dir == 1) idx = k * 4 + line;
                else idx = (3 - k) * 4 + line;
                v = tablero[idx];
                if (v != 0) {
                    if (cnt > 0 && vals[cnt - 1] == v) {
                        vals[cnt - 1] = v * 2;
                        pts = pts + v * 2;
                        if (pts > best) best = pts;
                    } else {
                        vals[cnt] = v;
                        cnt++;
                    }
                }
            }
            for (k = 0; k < 4; k++) {
                if (dir == 0) idx = line * 4 + k;
                else if (dir == 3) idx = line * 4 + 3 - k;
                else if (dir == 1) idx = k * 4 + line;
                else idx = (3 - k) * 4 + line;
                nb[idx] = k < cnt ? vals[k] : 0;
            }
        }
        cambio = 0;
        for (idx = 0; idx < 16; idx++) {
            guardar[idx] = tablero[idx];
            if (nb[idx] != tablero[idx]) cambio = 1;
        }
        if (cambio == 1) {
            for (idx = 0; idx < 16; idx++) tablero[idx] = nb[idx];
            LVGL.labelSetText(msg, "Combinacion! Sigue asi!");
        }
        pintar();
    }

    public static void init(int root) {
        int banner, r, c, i;

        IO.println("A2048 init start");
        banner = caja(root, 0, 0, 320, 34, BG);
        lbl(banner, 8, 3, "2048", LVGL.FONT_MONTSERRAT_14, 0xffffff);
        lbl(banner, 52, 18, "Desliza para combinar", LVGL.FONT_UNSCII_8, MUTED);

        lbl(root, 14, 40, "2048", LVGL.FONT_MONTSERRAT_26, YELLOW);
        lbl(root, 132, 52, "Une fichas hasta 2048", LVGL.FONT_UNSCII_8, MUTED);

        caja(root, 14, 80, 146, 34, PANEL);
        caja(root, 160, 80, 146, 34, PANEL);
        lblPts  = lbl(root, 22, 84, "PUNTOS\n8640", LVGL.FONT_UNSCII_8, TEXT);
        lblBest = lbl(root, 168, 84, "MEJOR\n12480", LVGL.FONT_UNSCII_8, YELLOW);

        caja(root, 14, 118, 292, 292, 0x111a2b);
        i = 0;
        for (r = 0; r < 4; r++) {
            for (c = 0; c < 4; c++) {
                if (i == 0) IO.println("A2048 casilla 0");
                cajaFicha[i] = caja(root, 18 + c * 67, 122 + r * 67, 63, 63, 0x232c3d);
                LVGL.setRadius(cajaFicha[i], 6, LVGL.PART_MAIN);
                lblFicha[i] = lbl(cajaFicha[i], 0, 0, "", LVGL.FONT_MONTSERRAT_14, TEXT);
                LVGL.objSetWidth(lblFicha[i], 63);
                LVGL.labelSetAlign(lblFicha[i], LVGL.ALIGN_CENTER);
                i++;
            }
        }

        msg = lbl(root, 14, 412, "Sigue asi! Estas a una combinacion del 2048",
                  LVGL.FONT_UNSCII_8, MUTED);
        LVGL.objSetWidth(msg, 292);
        LVGL.labelSetLongMode(msg, LVGL.LABEL_LONG_DOT);

        flecha[0] = boton(root, 14, 430, 60, 22, "<");
        flecha[1] = boton(root, 80, 430, 60, 22, "^");
        flecha[2] = boton(root, 146, 430, 60, 22, "v");
        flecha[3] = boton(root, 212, 430, 60, 22, ">");

        btnNueva    = boton(root, 14, 456, 146, 20, "Nueva partida");
        btnDeshacer = boton(root, 164, 456, 142, 20, "Deshacer");

        IO.println("A2048 loop listo i=" + i);
        IO.println("A2048 antes inicializar");
        inicializar();
        IO.println("A2048 despues inicializar");
        for (i = 0; i < 16; i++) guardar[i] = tablero[i];
        pintar();
    }

    public static void tick(int h) {
        int i;
        if (h == 0) return;
        if (h == btnNueva) {
            inicializar();
            for (i = 0; i < 16; i++) guardar[i] = tablero[i];
            LVGL.labelSetText(msg, "Nueva partida");
            pintar();
            return;
        }
        if (h == btnDeshacer) {
            for (i = 0; i < 16; i++) tablero[i] = guardar[i];
            LVGL.labelSetText(msg, "Movimiento deshecho");
            pintar();
            return;
        }
        for (i = 0; i < 4; i++) {
            if (h == flecha[i]) mover(i);
        }
    }

    public static void destroy() {
        int i;
        for (i = 0; i < 16; i++) {
            tablero[i] = 0;
            guardar[i] = 0;
            cajaFicha[i] = 0;
            lblFicha[i] = 0;
        }
        for (i = 0; i < 4; i++) flecha[i] = 0;
        pts = 0;
        best = 0;
        lblPts = 0;
        lblBest = 0;
        msg = 0;
        btnNueva = 0;
        btnDeshacer = 0;
    }
}
