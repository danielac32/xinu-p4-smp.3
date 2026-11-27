import esp32p4.HW;
import esp32p4.LVGL;

/**
 * Tictactoe.class — applet del dashboard.
 *
 * Tres en raya contra una CPU sencilla: centro, jugada ganadora, bloqueo y
 * luego esquinas.  El tablero son 9 botones con una etiqueta central.
 */
public class Tictactoe {

    static final int C_TEXT = 0xeaf2ff;
    static final int C_MUT  = 0x8ea3c8;
    static final int C_PAN  = 0x121d31;
    static final int C_BD   = 0x24334c;
    static final int C_X    = 0x4da3ff;
    static final int C_O    = 0xff6b8a;

    static final int[] LINEAS = {
        0,1,2, 3,4,5, 6,7,8,
        0,3,6, 1,4,7, 2,5,8,
        0,4,8, 2,4,6
    };
    static final int[] ORDEN = { 0, 2, 6, 8, 1, 3, 5, 7 };

    static int[] cas = new int[9];
    static int[] btn = new int[11];
    static int[] btnLbl = new int[11];
    static int[] cellLbl = new int[9];
    static int nBot;

    static int lblEstado, lblJug, lblEmp, lblCpu;
    static int ptsJug, ptsEmp, ptsCpu, turno, terminado;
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

    static int boton(int p, int x, int y, int w, int h, String s, int f, int bg) {
        int b = LVGL.btnCreate(p);
        limpio(b);
        LVGL.objSetPos(b, x, y);
        LVGL.objSetSize(b, w, h);
        LVGL.setRadius(b, 10, LVGL.PART_MAIN);
        LVGL.setBgColor(b, bg, LVGL.PART_MAIN);
        LVGL.setBgOpa(b, 255, LVGL.PART_MAIN);
        LVGL.setBorderColor(b, C_BD, LVGL.PART_MAIN);
        LVGL.setBorderWidth(b, 1, LVGL.PART_MAIN);
        int t = lbl(b, 0, 0, s, f, C_TEXT);
        LVGL.objSetAlign(t, LVGL.ALIGN_CENTER);
        btn[nBot] = b;
        btnLbl[nBot] = t;
        nBot++;
        return nBot - 1;
    }

    static int idBoton(int h) {
        for (int i = 0; i < nBot; i++) {
            if (h == btn[i] || (btnLbl[i] != 0 && h == btnLbl[i])) return i;
        }
        return -1;
    }

    /* ---------------- logica ----------------------------------------- */

    static int gana(int who) {
        for (int i = 0; i < 24; i += 3) {
            int a = LINEAS[i];
            int b = LINEAS[i + 1];
            int c = LINEAS[i + 2];
            if (cas[a] == who && cas[b] == who && cas[c] == who) return 1;
        }
        return 0;
    }

    static int libre() {
        for (int i = 0; i < 9; i++) if (cas[i] == 0) return 1;
        return 0;
    }

    static void marcar(int idx, int who) {
        cas[idx] = who;
        if (who == 1) {
            LVGL.labelSetText(cellLbl[idx], "X");
            LVGL.labelSetColor(cellLbl[idx], C_X, LVGL.PART_MAIN);
        } else {
            LVGL.labelSetText(cellLbl[idx], "O");
            LVGL.labelSetColor(cellLbl[idx], C_O, LVGL.PART_MAIN);
        }
    }

    static void fin(int who) {
        terminado = 1;
        if (who == 1) {
            ptsJug++;
            LVGL.labelSetText(lblEstado, "Ganaste!");
        } else if (who == 2) {
            ptsCpu++;
            LVGL.labelSetText(lblEstado, "Gana la CPU");
        } else {
            ptsEmp++;
            LVGL.labelSetText(lblEstado, "Empate");
        }
        LVGL.labelSetText(lblJug, "" + ptsJug);
        LVGL.labelSetText(lblEmp, "" + ptsEmp);
        LVGL.labelSetText(lblCpu, "" + ptsCpu);
    }

    static void revisar() {
        if (gana(1) == 1) { fin(1); return; }
        if (gana(2) == 1) { fin(2); return; }
        if (libre() == 0) fin(0);
    }

    static void cpu() {
        int jugada = -1;
        if (cas[4] == 0) {
            jugada = 4;
        } else {
            /* jugada ganadora de la CPU */
            for (int i = 0; i < 9 && jugada < 0; i++) {
                if (cas[i] == 0) {
                    cas[i] = 2;
                    int g = gana(2);
                    cas[i] = 0;
                    if (g == 1) jugada = i;
                }
            }
            /* bloquear a X */
            for (int i = 0; i < 9 && jugada < 0; i++) {
                if (cas[i] == 0) {
                    cas[i] = 1;
                    int g = gana(1);
                    cas[i] = 0;
                    if (g == 1) jugada = i;
                }
            }
            if (jugada < 0) {
                for (int i = 0; i < 8 && jugada < 0; i++) {
                    if (cas[ORDEN[i]] == 0) jugada = ORDEN[i];
                }
            }
        }
        if (jugada >= 0) {
            marcar(jugada, 2);
            revisar();
        }
    }

    static void nueva() {
        for (int i = 0; i < 9; i++) {
            cas[i] = 0;
            LVGL.labelSetText(cellLbl[i], "");
        }
        turno = 1;
        terminado = 0;
        LVGL.labelSetText(lblEstado, "Turno: X");
    }

    /* ---------------- contrato --------------------------------------- */

    public static void init(int root) {
        caja(root, 0, 0, 320, 480, 0x0b1220);

        lbl(root, 10, 6, "Tic Tac Toe", LVGL.FONT_MONTSERRAT_18, C_TEXT);
        lbl(root, 10, 30, "Modo: 1 jugador", LVGL.FONT_UNSCII_8, C_MUT);

        caja(root, 6, 48, 100, 42, C_PAN);
        caja(root, 110, 48, 100, 42, C_PAN);
        caja(root, 214, 48, 100, 42, C_PAN);
        lbl(root, 12, 50, "Jugador", LVGL.FONT_UNSCII_8, C_MUT);
        lbl(root, 116, 50, "Empates", LVGL.FONT_UNSCII_8, C_MUT);
        lbl(root, 220, 50, "CPU", LVGL.FONT_UNSCII_8, C_MUT);
        lblJug = lbl(root, 12, 65, "0", LVGL.FONT_MONTSERRAT_18, C_X);
        lblEmp = lbl(root, 116, 65, "0", LVGL.FONT_MONTSERRAT_18, C_TEXT);
        lblCpu = lbl(root, 220, 65, "0", LVGL.FONT_MONTSERRAT_18, C_O);

        lblEstado = lbl(root, 10, 98, "Turno: X", LVGL.FONT_MONTSERRAT_14, C_TEXT);

        for (int i = 0; i < 9; i++) {
            int c = i % 3;
            int r = i / 3;
            int id = boton(root, 15 + c * 100, 124 + r * 100, 88, 88, "",
                           LVGL.FONT_MONTSERRAT_26, 0x101b2f);
            cellLbl[i] = btnLbl[id];
        }

        boton(root, 15, 424, 145, 32, "Nueva partida", LVGL.FONT_MONTSERRAT_14, 0x1b2a42);
        boton(root, 160, 424, 145, 32, "Reiniciar marcador",
              LVGL.FONT_UNSCII_8, 0x1b2a42);

        ptsJug = 0;
        ptsEmp = 0;
        ptsCpu = 0;
        nueva();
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
        if (id == 9) { nueva(); return; }
        if (id == 10) {
            ptsJug = 0;
            ptsEmp = 0;
            ptsCpu = 0;
            LVGL.labelSetText(lblJug, "0");
            LVGL.labelSetText(lblEmp, "0");
            LVGL.labelSetText(lblCpu, "0");
            nueva();
            return;
        }
        if (terminado == 1 || turno != 1 || cas[id] != 0) return;
        marcar(id, 1);
        revisar();
        if (terminado == 0) {
            turno = 2;
            LVGL.labelSetText(lblEstado, "Turno: O");
            cpu();
            if (terminado == 0) {
                turno = 1;
                LVGL.labelSetText(lblEstado, "Turno: X");
            }
        }
    }

    public static void destroy() {
        nBot = 0;
        terminado = 0;
        turno = 1;
    }
}
