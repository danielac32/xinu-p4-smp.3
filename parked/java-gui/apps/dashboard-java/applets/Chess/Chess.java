import esp32p4.LVGL;

/**
 * Chess — tablero 8x8 con piezas, reloj y controles basicos.
 * tick(handle) selecciona y mueve; tick(0) baja el reloj cada ~50 llamadas.
 */
public class Chess {

    static final int BG    = 0x0b1220;
    static final int CARD  = 0x1a2740;
    static final int TEXT  = 0xeaf2ff;
    static final int MUTED = 0x9fb3d1;
    static final int CLARO = 0xebecd3;
    static final int OSCURO = 0x779556;

    static int[] casilla = new int[64];
    static int[] lblPieza = new int[64];
    static int[] piezas = new int[64];
    static int[] historia = new int[64];
    static int btnDeshacer, btnPistas, btnPausa, btnRendir;
    static int lblReloj, estado;

    static int seleccion, pausa, pistas, contador, reloj, ganador;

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
        LVGL.setBgColor(b, CARD, LVGL.PART_MAIN);
        LVGL.setBorderColor(b, 0x2a3a55, LVGL.PART_MAIN);
        LVGL.setBorderWidth(b, 1, LVGL.PART_MAIN);
        int t = lbl(b, 0, 0, s, LVGL.FONT_UNSCII_8, TEXT);
        LVGL.objSetAlign(t, LVGL.ALIGN_CENTER);
        return b;
    }

    static int colorCasilla(int i) {
        int fila = i / 8;
        int col = i % 8;
        if ((fila + col) % 2 == 0) return OSCURO;
        return CLARO;
    }

    static String columna(int c) {
        if (c == 0) return "a";
        if (c == 1) return "b";
        if (c == 2) return "c";
        if (c == 3) return "d";
        if (c == 4) return "e";
        if (c == 5) return "f";
        if (c == 6) return "g";
        return "h";
    }

    static String letraPieza(int v) {
        int a = v < 0 ? -v : v;
        if (a == 1) return "P";
        if (a == 2) return "N";
        if (a == 3) return "B";
        if (a == 4) return "R";
        if (a == 5) return "Q";
        if (a == 6) return "K";
        return "";
    }

    static void pintarCasilla(int i) {
        LVGL.setBgColor(casilla[i], colorCasilla(i), LVGL.PART_MAIN);
        LVGL.labelSetText(lblPieza[i], letraPieza(piezas[i]));
        if (piezas[i] > 0) LVGL.labelSetColor(lblPieza[i], 0xf8fafc, LVGL.PART_MAIN);
        else LVGL.labelSetColor(lblPieza[i], 0x111827, LVGL.PART_MAIN);
    }

    static void pintarTablero() {
        int i;
        for (i = 0; i < 64; i++) pintarCasilla(i);
    }

    static void guardar() {
        int i;
        for (i = 0; i < 64; i++) historia[i] = piezas[i];
    }

    static void relojTexto() {
        int m = reloj / 60;
        int s = reloj - m * 60;
        String txt = "CPU  05:00";
        if (m < 10) txt = "CPU  0" + m + ":";
        else txt = "CPU  " + m + ":";
        if (s < 10) txt = txt + "0" + s;
        else txt = txt + s;
        LVGL.labelSetText(lblReloj, txt);
    }

    static void moverPieza(int desde, int hasta) {
        piezas[hasta] = piezas[desde];
        piezas[desde] = 0;
        pintarCasilla(desde);
        pintarCasilla(hasta);
    }

    /** Respuesta sencilla de la CPU: baja un peon una fila. */
    static void cpu() {
        int i, destino;
        for (i = 8; i < 64; i++) {
            destino = i + 8;
            if (piezas[i] < 0 && destino < 64 && piezas[destino] == 0) {
                moverPieza(i, destino);
                return;
            }
        }
    }

    public static void init(int root) {
        int banner, panel, tablero, r, c, i, t;

        banner = caja(root, 0, 0, 320, 34, BG);
        lbl(banner, 8, 3, "Ajedrez", LVGL.FONT_MONTSERRAT_14, TEXT);
        lbl(banner, 96, 18, "Clasica - vs CPU", LVGL.FONT_UNSCII_8, 0x34d399);

        panel = caja(root, 8, 40, 304, 30, CARD);
        lbl(panel, 8, 7, "CPU", LVGL.FONT_MONTSERRAT_14, TEXT);
        lblReloj = lbl(panel, 150, 10, "CPU  05:00", LVGL.FONT_UNSCII_8, 0xfacc15);

        tablero = caja(root, 16, 76, 288, 288, BG);
        for (r = 0; r < 8; r++) {
            for (c = 0; c < 8; c++) {
                i = r * 8 + c;
                casilla[i] = caja(tablero, c * 36, r * 36, 36, 36, colorCasilla(i));
                lblPieza[i] = lbl(casilla[i], 0, 0, "", LVGL.FONT_MONTSERRAT_14, TEXT);
                LVGL.objSetWidth(lblPieza[i], 36);
                LVGL.labelSetAlign(lblPieza[i], LVGL.ALIGN_CENTER);
            }
        }

        /* Posicion inicial */
        for (i = 0; i < 64; i++) piezas[i] = 0;
        piezas[0]=-4; piezas[1]=-2; piezas[2]=-3; piezas[3]=-5;
        piezas[4]=-6; piezas[5]=-3; piezas[6]=-2; piezas[7]=-4;
        piezas[8]=-1; piezas[9]=-1; piezas[10]=-1; piezas[11]=-1;
        piezas[12]=-1; piezas[13]=-1; piezas[14]=-1; piezas[15]=-1;
        piezas[48]=1; piezas[49]=1; piezas[50]=1; piezas[51]=1;
        piezas[52]=1; piezas[53]=1; piezas[54]=1; piezas[55]=1;
        piezas[56]=4; piezas[57]=2; piezas[58]=3; piezas[59]=5;
        piezas[60]=6; piezas[61]=3; piezas[62]=2; piezas[63]=4;
        guardar();
        pintarTablero();

        caja(root, 8, 368, 304, 26, CARD);
        t = lbl(root, 16, 373, "JUGADOR  Blancas", LVGL.FONT_UNSCII_8, TEXT);
        LVGL.objSetWidth(t, 180);

        btnDeshacer = boton(root, 16, 400, 72, 28, "Deshacer");
        btnPistas   = boton(root, 94, 400, 72, 28, "Pistas");
        btnPausa    = boton(root, 172, 400, 72, 28, "Pausa");
        btnRendir   = boton(root, 250, 400, 54, 28, "Rendir");

        estado = lbl(root, 12, 436, "Toca una pieza blanca y luego su destino",
                     LVGL.FONT_UNSCII_8, MUTED);
        LVGL.objSetWidth(estado, 296);
        LVGL.labelSetLongMode(estado, LVGL.LABEL_LONG_WRAP);

        seleccion = -1;
        pausa = 0;
        pistas = 0;
        contador = 0;
        reloj = 300;
        ganador = 0;
        relojTexto();
    }

    public static void tick(int h) {
        int i, f, c;
        if (h == 0) {
            if (pausa == 0 && ganador == 0) {
                contador++;
                if (contador >= 50) {
                    contador = 0;
                    if (reloj > 0) reloj--;
                    relojTexto();
                }
            }
            return;
        }
        if (h == btnPausa) {
            pausa = 1 - pausa;
            LVGL.labelSetText(estado, pausa == 1 ? "Partida en pausa" : "Partida reanudada");
            return;
        }
        if (h == btnDeshacer) {
            for (i = 0; i < 64; i++) piezas[i] = historia[i];
            seleccion = -1;
            pintarTablero();
            LVGL.labelSetText(estado, "Movimiento deshecho");
            return;
        }
        if (h == btnPistas) {
            pistas = 1 - pistas;
            if (pistas == 1) LVGL.labelSetText(estado, "Pista: mueve un peon hacia adelante");
            else LVGL.labelSetText(estado, "Pistas desactivadas");
            return;
        }
        if (h == btnRendir) {
            ganador = 1;
            LVGL.labelSetText(estado, "Rendicion: gana la CPU");
            return;
        }
        if (ganador == 1 || pausa == 1) return;
        for (i = 0; i < 64; i++) {
            if (h == casilla[i]) {
                if (seleccion < 0) {
                    if (piezas[i] > 0) {
                        guardar();
                        seleccion = i;
                        LVGL.setBgColor(casilla[i], 0xfacc15, LVGL.PART_MAIN);
                        LVGL.labelSetText(estado, "Pieza seleccionada - elige destino");
                    }
                } else if (seleccion == i) {
                    pintarCasilla(i);
                    seleccion = -1;
                    LVGL.labelSetText(estado, "Seleccion cancelada");
                } else {
                    moverPieza(seleccion, i);
                    f = seleccion / 8;
                    c = seleccion % 8;
                    seleccion = -1;
                    LVGL.labelSetText(estado, "Movimiento " + columna(c) +
                                      "" + (8 - f) + " -> " + columna(i % 8) +
                                      "" + (8 - i / 8));
                    cpu();
                }
                return;
            }
        }
    }

    public static void destroy() {
        int i;
        for (i = 0; i < 64; i++) {
            casilla[i] = 0;
            lblPieza[i] = 0;
            piezas[i] = 0;
            historia[i] = 0;
        }
        btnDeshacer = 0;
        btnPistas = 0;
        btnPausa = 0;
        btnRendir = 0;
        lblReloj = 0;
        estado = 0;
        seleccion = -1;
        pausa = 0;
        pistas = 0;
        contador = 0;
        reloj = 0;
        ganador = 0;
    }
}
