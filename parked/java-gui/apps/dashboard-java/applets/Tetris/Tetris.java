import esp32p4.HW;
import esp32p4.LVGL;

/**
 * Tetris.class — applet del dashboard.
 *
 * Tablero de 10x20 celdas de 24 px a la izquierda y columna de datos a la
 * derecha.  Las siete piezas se guardan como 4 pares de coordenadas y se
 * giran con una transformacion entera.
 */
public class Tetris {

    static final int C_TEXT = 0xeaf2ff;
    static final int C_MUT  = 0x8ea3c8;
    static final int C_PAN  = 0x121d31;
    static final int C_BD   = 0x24334c;
    static final int C_GRID = 0x14213a;

    /* 7 piezas x 4 bloques x (x,y) en una rejilla 4x4 */
    static final int[] FORMA = {
        0,1, 1,1, 2,1, 3,1,
        0,0, 1,0, 0,1, 1,1,
        1,0, 0,1, 1,1, 2,1,
        1,0, 2,0, 0,1, 1,1,
        0,0, 1,0, 1,1, 2,1,
        0,0, 0,1, 1,1, 2,1,
        3,0, 0,1, 1,1, 2,1
    };
    static final int[] PCOL = {
        0x22d3ee, 0xfacc15, 0xa855f7, 0x22c55e,
        0xef4444, 0x3b82f6, 0xf97316
    };

    static int[] tab = new int[200];
    static int[] celdaObj = new int[200];
    static int[] prevObj = new int[16];

    static int pieza, sig, rot, px, py;
    static int pts, nivel, lineas, caidas, gameover;

    static int lblPts, lblNiv, lblLin;
    static int ultimoH, ultimoMs;
    static int[] boton = new int[2];
    static int[] botonLbl = new int[2];
    static int nBot;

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
        int tx = lbl(b, 0, 0, s, LVGL.FONT_MONTSERRAT_14, C_TEXT);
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

    /* ---------------- piezas ----------------------------------------- */

    /** Celda del tablero que ocupa el bloque i de una pieza, o -1 si sale. */
    static int celda(int tipo, int r, int ox, int oy, int i) {
        int b = tipo * 8 + i * 2;
        int x = FORMA[b];
        int y = FORMA[b + 1];
        for (int k = 0; k < r; k++) {
            int nx = 3 - y;
            y = x;
            x = nx;
        }
        x += ox;
        y += oy;
        if (x < 0 || x >= 10 || y < 0 || y >= 20) return -1;
        return y * 10 + x;
    }

    static int colision(int tipo, int r, int ox, int oy) {
        for (int i = 0; i < 4; i++) {
            int idx = celda(tipo, r, ox, oy, i);
            if (idx < 0) return 1;
            if (tab[idx] != 0) return 1;
        }
        return 0;
    }

    static void pintarTodo() {
        for (int i = 0; i < 200; i++) {
            if (tab[i] == 0) {
                LVGL.objAddFlag(celdaObj[i], LVGL.FLAG_HIDDEN);
            } else {
                LVGL.objClearFlag(celdaObj[i], LVGL.FLAG_HIDDEN);
                LVGL.setBgColor(celdaObj[i], PCOL[tab[i] - 1], LVGL.PART_MAIN);
            }
        }
        if (gameover == 0) {
            for (int i = 0; i < 4; i++) {
                int idx = celda(pieza, rot, px, py, i);
                if (idx >= 0) {
                    LVGL.objClearFlag(celdaObj[idx], LVGL.FLAG_HIDDEN);
                    LVGL.setBgColor(celdaObj[idx], PCOL[pieza], LVGL.PART_MAIN);
                }
            }
        }
    }

    static void pintarPrevio() {
        for (int i = 0; i < 16; i++) LVGL.objAddFlag(prevObj[i], LVGL.FLAG_HIDDEN);
        for (int i = 0; i < 4; i++) {
            int b = sig * 8 + i * 2;
            int idx = FORMA[b + 1] * 4 + FORMA[b];
            LVGL.objClearFlag(prevObj[idx], LVGL.FLAG_HIDDEN);
            LVGL.setBgColor(prevObj[idx], PCOL[sig], LVGL.PART_MAIN);
        }
    }

    static void datos() {
        LVGL.labelSetText(lblPts, "" + pts);
        LVGL.labelSetText(lblNiv, "" + nivel);
        LVGL.labelSetText(lblLin, "" + lineas);
    }

    static void fijar() {
        for (int i = 0; i < 4; i++) {
            int idx = celda(pieza, rot, px, py, i);
            if (idx >= 0) tab[idx] = pieza + 1;
        }

        int clears = 0;
        int row = 19;
        while (row >= 0) {
            int full = 1;
            for (int c = 0; c < 10; c++) {
                if (tab[row * 10 + c] == 0) full = 0;
            }
            if (full == 1) {
                clears++;
                for (int r = row; r > 0; r--) {
                    for (int c = 0; c < 10; c++) {
                        tab[r * 10 + c] = tab[(r - 1) * 10 + c];
                    }
                }
                for (int c = 0; c < 10; c++) tab[c] = 0;
            } else {
                row--;
            }
        }

        lineas += clears;
        pts += clears * 100 * nivel;
        nivel = 1 + lineas / 10;
        if (nivel > 9) nivel = 9;

        pieza = sig;
        sig = (sig * 5 + 3 + lineas) % 7;
        rot = 0;
        px = 3;
        py = 0;
        if (colision(pieza, rot, px, py) == 1) gameover = 1;
        datos();
        pintarPrevio();
    }

    static void bajar() {
        if (gameover == 1) return;
        if (colision(pieza, rot, px, py + 1) == 0) {
            py++;
        } else {
            fijar();
        }
        pintarTodo();
    }

    /* ---------------- contrato --------------------------------------- */

    public static void init(int root) {
        caja(root, 0, 0, 320, 480, 0x070d18);

        /* tablero y rejilla */
        caja(root, 0, 0, 240, 480, 0x070d18);
        for (int c = 0; c <= 10; c++) caja(root, c * 24, 0, 1, 480, C_GRID);
        for (int r = 0; r <= 20; r++) caja(root, 0, r * 24, 240, 1, C_GRID);

        for (int i = 0; i < 200; i++) {
            int c = i % 10;
            int r = i / 10;
            celdaObj[i] = caja(root, c * 24, r * 24, 23, 23, PCOL[0]);
            LVGL.objAddFlag(celdaObj[i], LVGL.FLAG_HIDDEN);
        }

        /* columna derecha */
        lbl(root, 246, 6, "TETRIS", LVGL.FONT_MONTSERRAT_14, 0xfacc15);
        lbl(root, 246, 34, "PTS", LVGL.FONT_UNSCII_8, C_MUT);
        lblPts = lbl(root, 246, 48, "0", LVGL.FONT_MONTSERRAT_14, C_TEXT);
        lbl(root, 246, 72, "NIV", LVGL.FONT_UNSCII_8, C_MUT);
        lblNiv = lbl(root, 246, 86, "1", LVGL.FONT_MONTSERRAT_14, C_TEXT);
        lbl(root, 246, 110, "LIN", LVGL.FONT_UNSCII_8, C_MUT);
        lblLin = lbl(root, 246, 124, "0", LVGL.FONT_MONTSERRAT_14, C_TEXT);
        lbl(root, 246, 148, "SIGUIENTE", LVGL.FONT_UNSCII_8, C_MUT);
        caja(root, 244, 168, 74, 62, C_PAN);
        for (int i = 0; i < 16; i++) {
            int c = i % 4;
            int r = i / 4;
            prevObj[i] = caja(root, 252 + c * 14, 174 + r * 14, 12, 12, PCOL[0]);
            LVGL.objAddFlag(prevObj[i], LVGL.FLAG_HIDDEN);
        }

        boton(root, 246, 386, 70, 32, "CAE");
        boton(root, 246, 426, 70, 32, "GIRA");

        for (int i = 0; i < 200; i++) tab[i] = 0;
        pieza = 0;
        sig = 2;
        rot = 0;
        px = 3;
        py = 0;
        pts = 0;
        nivel = 1;
        lineas = 0;
        caidas = 0;
        gameover = 0;
        datos();
        pintarPrevio();
        pintarTodo();
    }

    public static void tick(int h) {
        if (h != 0) {
            /* una pulsacion LVGL llega una vez por cada ancestor */
            int ahora = HW.millis();
            if (h == ultimoH && ahora - ultimoMs < 220) return;
            ultimoH = h;
            ultimoMs = ahora;
            int id = idBoton(h);
            if (id < 0 || gameover == 1) return;
            if (id == 0) {
                bajar();
                caidas = 0;
            } else if (id == 1) {
                int nr = (rot + 1) % 4;
                if (colision(pieza, nr, px, py) == 0) rot = nr;
                pintarTodo();
            }
            return;
        }
        if (gameover == 1) return;
        caidas++;
        if (caidas >= 5) {
            caidas = 0;
            bajar();
        }
    }

    public static void destroy() {
        nBot = 0;
        gameover = 0;
        caidas = 0;
    }
}
