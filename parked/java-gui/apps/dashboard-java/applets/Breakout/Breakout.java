import esp32p4.LVGL;

/**
 * Breakout — 6x8 ladrillos, paleta, pelota y HUD.
 * La pelota rebota en cada llamada a tick(0); los botones mueven la paleta.
 */
public class Breakout {

    static final int BG    = 0x0b1220;
    static final int CARD  = 0x1a2740;
    static final int TEXT  = 0xeaf2ff;
    static final int MUTED = 0x9fb3d1;
    static final int GREEN = 0x34d399;

    static int[] ladrillo = new int[48];
    static int[] vivo     = new int[48];
    static int pelota, paleta;
    static int lblScore, lblRecord, lblBloques, estado;
    static int btnIzq, btnDer, btnReinicia;

    static int ballX, ballY, velX, velY, paletaX;
    static int puntos, record, bloques, fin;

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
        int t = lbl(b, 0, 0, s, LVGL.FONT_MONTSERRAT_14, TEXT);
        LVGL.objSetAlign(t, LVGL.ALIGN_CENTER);
        return b;
    }

    static int colorFila(int r) {
        if (r == 0) return 0xe74c3c;
        if (r == 1) return 0xe67e22;
        if (r == 2) return 0xf1c40f;
        if (r == 3) return 0x2ecc71;
        if (r == 4) return 0x3498db;
        return 0x9b59b6;
    }

    static void actualizar() {
        LVGL.labelSetText(lblScore, "" + puntos);
        LVGL.labelSetText(lblRecord, "" + record);
        LVGL.labelSetText(lblBloques, "" + bloques);
    }

    static void reiniciar() {
        int i;
        for (i = 0; i < 48; i++) {
            vivo[i] = 1;
            LVGL.setBgColor(ladrillo[i], colorFila(i / 8), LVGL.PART_MAIN);
        }
        bloques = 48;
        puntos = 1250;
        ballX = 142;
        ballY = 280;
        velX = 2;
        velY = -2;
        paletaX = 122;
        fin = 0;
        LVGL.objSetPos(paleta, paletaX, 320);
        LVGL.objSetPos(pelota, ballX, ballY);
        LVGL.labelSetText(estado, "Nivel 3 - usa < y > para mover la paleta");
        actualizar();
    }

    public static void init(int root) {
        int banner, campo, r, c, i;

        banner = caja(root, 0, 0, 320, 34, BG);
        lbl(banner, 8, 3, "Breakout", LVGL.FONT_MONTSERRAT_14, TEXT);
        lbl(banner, 108, 18, "Nivel 3", LVGL.FONT_UNSCII_8, GREEN);

        caja(root, 8, 40, 100, 38, CARD);
        caja(root, 110, 40, 100, 38, CARD);
        caja(root, 212, 40, 100, 38, CARD);
        lbl(root, 14, 43, "Puntuacion", LVGL.FONT_UNSCII_8, MUTED);
        lbl(root, 116, 43, "Record", LVGL.FONT_UNSCII_8, MUTED);
        lbl(root, 218, 43, "Bloques", LVGL.FONT_UNSCII_8, MUTED);
        lblScore   = lbl(root, 14, 59, "1250", LVGL.FONT_MONTSERRAT_14, TEXT);
        lblRecord  = lbl(root, 116, 59, "5400", LVGL.FONT_MONTSERRAT_14, GREEN);
        lblBloques = lbl(root, 218, 59, "48", LVGL.FONT_MONTSERRAT_14, 0xfacc15);

        campo = caja(root, 10, 84, 300, 348, BG);
        LVGL.setBorderColor(campo, 0x1e2a40, LVGL.PART_MAIN);
        LVGL.setBorderWidth(campo, 1, LVGL.PART_MAIN);

        i = 0;
        for (r = 0; r < 6; r++) {
            for (c = 0; c < 8; c++) {
                ladrillo[i] = caja(campo, 3 + c * 37, 24 + r * 19, 34, 16, colorFila(r));
                LVGL.setRadius(ladrillo[i], 3, LVGL.PART_MAIN);
                vivo[i] = 1;
                i++;
            }
        }

        paleta = caja(campo, 122, 320, 56, 8, 0x4da3ff);
        LVGL.setRadius(paleta, 4, LVGL.PART_MAIN);
        pelota = caja(campo, 142, 280, 8, 8, 0xffffff);
        LVGL.setRadius(pelota, 999, LVGL.PART_MAIN);

        estado = lbl(root, 10, 438, "Nivel 3 - usa < y > para mover la paleta",
                     LVGL.FONT_UNSCII_8, MUTED);
        btnIzq      = boton(root, 10, 456, 96, 20, "<");
        btnDer      = boton(root, 112, 456, 96, 20, ">");
        btnReinicia = boton(root, 214, 456, 96, 20, "Reiniciar");

        puntos = 1250;
        record = 5400;
        reiniciar();
    }

    /** Un paso de la pelota; comprueba paredes, paleta y ladrillos. */
    static void paso() {
        int nx, ny, i, rx, ry;
        if (fin == 1) return;
        nx = ballX + velX;
        ny = ballY + velY;
        if (nx < 0 || nx > 292) {
            velX = -velX;
            nx = ballX + velX;
        }
        if (ny < 0) {
            velY = -velY;
            ny = ballY + velY;
        }
        if (ny + 8 >= 320 && ny <= 328 && nx + 8 >= paletaX && nx <= paletaX + 56) {
            velY = -2;
            ny = 319;
        }
        for (i = 0; i < 48; i++) {
            if (vivo[i] == 1) {
                rx = 3 + (i % 8) * 37;
                ry = 24 + (i / 8) * 19;
                if (nx + 8 > rx && nx < rx + 34 && ny + 8 > ry && ny < ry + 16) {
                    vivo[i] = 0;
                    LVGL.setBgColor(ladrillo[i], BG, LVGL.PART_MAIN);
                    velY = -velY;
                    puntos = puntos + 10;
                    if (puntos > record) record = puntos;
                    bloques = bloques - 1;
                    actualizar();
                    break;
                }
            }
        }
        ballX = nx;
        ballY = ny;
        LVGL.objSetPos(pelota, ballX, ballY);
        if (ballY > 348) {
            fin = 1;
            LVGL.labelSetText(estado, "GAME OVER - pulsa Reiniciar");
        } else if (bloques == 0) {
            fin = 1;
            LVGL.labelSetText(estado, "GANASTE! - nivel superado");
        }
    }

    public static void tick(int h) {
        if (h == 0) {
            paso();
            return;
        }
        if (h == btnIzq) {
            paletaX = paletaX - 12;
            if (paletaX < 0) paletaX = 0;
            LVGL.objSetPos(paleta, paletaX, 320);
        } else if (h == btnDer) {
            paletaX = paletaX + 12;
            if (paletaX > 244) paletaX = 244;
            LVGL.objSetPos(paleta, paletaX, 320);
        } else if (h == btnReinicia) {
            reiniciar();
        }
    }

    public static void destroy() {
        int i;
        for (i = 0; i < 48; i++) {
            ladrillo[i] = 0;
            vivo[i] = 0;
        }
        pelota = 0;
        paleta = 0;
        lblScore = 0;
        lblRecord = 0;
        lblBloques = 0;
        estado = 0;
        btnIzq = 0;
        btnDer = 0;
        btnReinicia = 0;
        ballX = 0;
        ballY = 0;
        velX = 0;
        velY = 0;
        paletaX = 0;
        puntos = 0;
        record = 0;
        bloques = 0;
        fin = 0;
    }
}
