import esp32p4.HW;
import esp32p4.LVGL;

/**
 * Snake.class — applet del dashboard.
 *
 * Serpiente sobre rejilla de 30x25 celdas de 10 px.  El cuerpo se dibuja
 * con cajas reutilizadas: se ocultan las que no estan en uso.
 */
public class Snake {

    static final int C_BG   = 0x080e1a;
    static final int C_TEXT = 0xeaf2ff;
    static final int C_MUT  = 0x8ea3c8;
    static final int C_PAN  = 0x131f34;
    static final int C_BD   = 0x25344d;
    static final int C_GRID = 0x142944;

    static final int AX = 10;
    static final int AY = 98;
    static final int COLS = 30;
    static final int ROWS = 25;
    static final int CELL = 10;
    static final int MAX = 100;

    static final int[] DX = { 0, 1, 0, -1 };
    static final int[] DY = { -1, 0, 1, 0 };

    static int[] segX = new int[MAX];
    static int[] segY = new int[MAX];
    static int[] segObj = new int[MAX];

    static int foodObj;
    static int len, dir, nextDir, sx, sy, fx, fy;
    static int score, record, estado, pasos;

    static int lblEstado, lblPts, lblLen, lblRec;
    static int ultimoH, ultimoMs;
    static int[] boton = new int[6];
    static int[] botonLbl = new int[6];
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
        int t = lbl(b, 0, 0, s, LVGL.FONT_MONTSERRAT_14, C_TEXT);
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

    /* ---------------- logica ----------------------------------------- */

    static void nuevaComida() {
        fx = (fx * 7 + 13) % COLS;
        fy = (fy * 11 + 7) % ROWS;
        for (int k = 0; k < 8; k++) {
            int choque = 0;
            for (int i = 0; i < len; i++) {
                if (segX[i] == fx && segY[i] == fy) choque = 1;
            }
            if (choque == 0) return;
            fx = (fx + 9) % COLS;
            fy = (fy + 5) % ROWS;
        }
    }

    static void reiniciar() {
        len = 5;
        dir = 1;
        nextDir = 1;
        sx = 15;
        sy = 12;
        fx = 22;
        fy = 12;
        score = 0;
        estado = 0;
        pasos = 0;
        for (int i = 0; i < MAX; i++) {
            segX[i] = 15 - i;
            segY[i] = 12;
        }
        pintar();
    }

    static void mover() {
        dir = nextDir;
        int nx = sx + DX[dir];
        int ny = sy + DY[dir];

        if (nx < 0 || nx >= COLS || ny < 0 || ny >= ROWS) {
            estado = 2;
            pintar();
            return;
        }
        for (int i = 0; i < len - 1; i++) {
            if (segX[i] == nx && segY[i] == ny) {
                estado = 2;
                pintar();
                return;
            }
        }
        for (int i = len - 1; i > 0; i--) {
            segX[i] = segX[i - 1];
            segY[i] = segY[i - 1];
        }
        segX[0] = nx;
        segY[0] = ny;

        if (nx == fx && ny == fy) {
            if (len < MAX) len++;
            score += 10;
            if (score > record) record = score;
            nuevaComida();
        }
        pintar();
    }

    static void pintar() {
        for (int i = 0; i < MAX; i++) {
            if (i < len) {
                LVGL.objClearFlag(segObj[i], LVGL.FLAG_HIDDEN);
                LVGL.objSetPos(segObj[i], AX + segX[i] * CELL, AY + segY[i] * CELL);
                LVGL.setBgColor(segObj[i], i == 0 ? 0x22c55e : 0x4ade80, LVGL.PART_MAIN);
            } else {
                LVGL.objAddFlag(segObj[i], LVGL.FLAG_HIDDEN);
            }
        }
        LVGL.objSetPos(foodObj, AX + fx * CELL, AY + fy * CELL);

        LVGL.labelSetText(lblPts, "" + score);
        LVGL.labelSetText(lblLen, "" + len);
        LVGL.labelSetText(lblRec, "" + record);
        if (estado == 0) LVGL.labelSetText(lblEstado, "EN JUEGO");
        else if (estado == 1) LVGL.labelSetText(lblEstado, "PAUSA");
        else LVGL.labelSetText(lblEstado, "FIN");
    }

    /* ---------------- contrato --------------------------------------- */

    public static void init(int root) {
        caja(root, 0, 0, 320, 480, C_BG);

        lbl(root, 10, 6, "Snake", LVGL.FONT_MONTSERRAT_18, C_TEXT);
        lblEstado = lbl(root, 190, 12, "EN JUEGO", LVGL.FONT_MONTSERRAT_14, 0x4ade80);

        /* tres tarjetas */
        caja(root, 6, 44, 100, 46, C_PAN);
        caja(root, 110, 44, 100, 46, C_PAN);
        caja(root, 214, 44, 100, 46, C_PAN);
        lbl(root, 12, 47, "Puntos", LVGL.FONT_UNSCII_8, C_MUT);
        lbl(root, 116, 47, "Longitud", LVGL.FONT_UNSCII_8, C_MUT);
        lbl(root, 220, 47, "Record", LVGL.FONT_UNSCII_8, C_MUT);
        lblPts = lbl(root, 12, 64, "0", LVGL.FONT_MONTSERRAT_18, 0x4ade80);
        lblLen = lbl(root, 116, 64, "5", LVGL.FONT_MONTSERRAT_18, C_TEXT);
        lblRec = lbl(root, 220, 64, "0", LVGL.FONT_MONTSERRAT_18, 0xfacc15);

        /* arena y rejilla: fondo primero, lineas despues */
        caja(root, AX - 2, AY - 2, 304, 254, 0x050a13);
        caja(root, AX, AY, COLS * CELL, ROWS * CELL, C_BG);
        for (int i = 0; i <= COLS; i++) {
            caja(root, AX + i * CELL, AY, 1, ROWS * CELL, C_GRID);
        }
        for (int j = 0; j <= ROWS; j++) {
            caja(root, AX, AY + j * CELL, COLS * CELL, 1, C_GRID);
        }

        for (int i = 0; i < MAX; i++) {
            segObj[i] = caja(root, AX, AY, CELL, CELL, 0x4ade80);
            LVGL.setRadius(segObj[i], 2, LVGL.PART_MAIN);
            LVGL.objAddFlag(segObj[i], LVGL.FLAG_HIDDEN);
        }
        foodObj = caja(root, AX, AY, CELL, CELL, 0xf43f5e);
        LVGL.setRadius(foodObj, 999, LVGL.PART_MAIN);

        /* D-pad y controles */
        boton(root, 135, 354, 50, 28, "^", 0x1b2a42);
        boton(root, 80, 384, 50, 28, "<", 0x1b2a42);
        boton(root, 135, 384, 50, 28, "v", 0x1b2a42);
        boton(root, 190, 384, 50, 28, ">", 0x1b2a42);
        boton(root, 60, 420, 90, 30, "Pausa", 0x1b2a42);
        boton(root, 170, 420, 90, 30, "Reiniciar", 0x1b2a42);

        record = 0;
        reiniciar();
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
            if (id == 0 && dir != 2) nextDir = 0;
            else if (id == 1 && dir != 1) nextDir = 3;
            else if (id == 2 && dir != 0) nextDir = 2;
            else if (id == 3 && dir != 3) nextDir = 1;
            else if (id == 4) {
                if (estado != 2) estado = 1 - estado;
                pintar();
            } else if (id == 5) {
                reiniciar();
            }
            return;
        }
        if (estado != 0) return;
        pasos++;
        if (pasos >= 9) {
            pasos = 0;
            mover();
        }
    }

    public static void destroy() {
        nBot = 0;
        estado = 0;
        pasos = 0;
    }
}
