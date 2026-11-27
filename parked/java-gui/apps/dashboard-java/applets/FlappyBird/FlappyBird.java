import esp32p4.LVGL;

/**
 * FlappyBird — cielo, tuberias, pájaro con gravedad y suelo.
 * tick(0) mueve el mundo; cualquier otro handle da el impulso.
 */
public class FlappyBird {

    static final int BG = 0x0b1220;

    static int[] tubo = new int[8];
    static int[] pipeX = new int[2];
    static int[] gapY = new int[2];
    static int[] pasado = new int[2];
    static int[] nube = new int[6];
    static int ave, ojo, pupila, lblScore, lblMejor, texto1, texto2, textoFin;

    static int birdY, vel, score, mejor, fin, arranque, contador;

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

    static int mezcla(int a, int b, int t) {
        int ar = (a >> 16) & 255;
        int ag = (a >> 8) & 255;
        int ab = a & 255;
        int br = (b >> 16) & 255;
        int bg = (b >> 8) & 255;
        int bb = b & 255;
        int r = ar + (br - ar) * t / 100;
        int g = ag + (bg - ag) * t / 100;
        int az = ab + (bb - ab) * t / 100;
        return (r << 16) | (g << 8) | az;
    }

    static void placeTubos() {
        int i, k;
        for (i = 0; i < 2; i++) {
            k = i * 4;
            LVGL.objSetPos(tubo[k], pipeX[i], 34);
            LVGL.objSetHeight(tubo[k], gapY[i] - 34);
            LVGL.objSetPos(tubo[k + 1], pipeX[i] - 4, gapY[i] - 12);
            LVGL.objSetHeight(tubo[k + 1], 12);
            LVGL.objSetPos(tubo[k + 2], pipeX[i], gapY[i] + 90);
            LVGL.objSetHeight(tubo[k + 2], 420 - gapY[i] - 90);
            LVGL.objSetPos(tubo[k + 3], pipeX[i] - 4, gapY[i] + 90);
            LVGL.objSetHeight(tubo[k + 3], 12);
        }
    }

    static void marcador() {
        LVGL.labelSetText(lblScore, "Score " + score);
        LVGL.labelSetText(lblMejor, "Mejor " + mejor);
    }

    static void reiniciar() {
        birdY = 210;
        vel = 0;
        score = 0;
        fin = 0;
        arranque = 0;
        contador = 0;
        pipeX[0] = 110;
        pipeX[1] = 250;
        gapY[0] = 170;
        gapY[1] = 215;
        pasado[0] = 0;
        pasado[1] = 0;
        LVGL.objSetPos(ave, 70, birdY);
        LVGL.objSetPos(ojo, 80, birdY + 5);
        LVGL.objSetPos(pupila, 82, birdY + 7);
        placeTubos();
        LVGL.objClearFlag(texto1, LVGL.FLAG_HIDDEN);
        LVGL.objClearFlag(texto2, LVGL.FLAG_HIDDEN);
        LVGL.objAddFlag(textoFin, LVGL.FLAG_HIDDEN);
        marcador();
    }

    public static void init(int root) {
        int fondo, i, o;

        fondo = caja(root, 0, 0, 320, 480, BG);
        for (i = 0; i < 12; i++) {
            caja(fondo, 0, 34 + i * 33, 320, 33,
                 mezcla(0x4fc3f7, 0xa1e9ff, i * 100 / 11));
        }
        for (i = 0; i < 3; i++) {
            caja(fondo, 0, 420 + i * 20, 320, 20,
                 i == 0 ? 0x8bc34a : (i == 1 ? 0x7cb342 : 0x689f38));
        }
        caja(fondo, 0, 418, 320, 3, 0x33691e);

        lblScore = lbl(root, 10, 42, "Score 0", LVGL.FONT_MONTSERRAT_14, 0xffffff);
        lblMejor = lbl(root, 226, 42, "Mejor 12", LVGL.FONT_MONTSERRAT_14, 0xffffff);

        for (i = 0; i < 6; i++) {
            nube[i] = caja(fondo, 0, 0, 34, 14, 0xffffff);
            LVGL.setRadius(nube[i], 999, LVGL.PART_MAIN);
            LVGL.setBgOpa(nube[i], 180, LVGL.PART_MAIN);
        }
        LVGL.objSetPos(nube[0], 30, 90);
        LVGL.objSetPos(nube[1], 58, 84);
        LVGL.objSetPos(nube[2], 44, 96);
        LVGL.objSetPos(nube[3], 200, 130);
        LVGL.objSetPos(nube[4], 228, 124);
        LVGL.objSetPos(nube[5], 214, 136);

        for (i = 0; i < 2; i++) {
            o = i * 4;
            tubo[o] = caja(fondo, 0, 34, 52, 120, 0x4caf50);
            tubo[o + 1] = caja(fondo, 0, 120, 60, 12, 0x388e3c);
            tubo[o + 2] = caja(fondo, 0, 300, 52, 100, 0x4caf50);
            tubo[o + 3] = caja(fondo, 0, 300, 60, 12, 0x388e3c);
            LVGL.setBorderColor(tubo[o], 0x2e7d32, LVGL.PART_MAIN);
            LVGL.setBorderWidth(tubo[o], 1, LVGL.PART_MAIN);
            LVGL.setBorderColor(tubo[o + 2], 0x2e7d32, LVGL.PART_MAIN);
            LVGL.setBorderWidth(tubo[o + 2], 1, LVGL.PART_MAIN);
        }

        ave = caja(fondo, 70, 210, 20, 20, 0xfacc15);
        LVGL.setRadius(ave, 999, LVGL.PART_MAIN);
        LVGL.setBorderColor(ave, 0xd39b0b, LVGL.PART_MAIN);
        LVGL.setBorderWidth(ave, 1, LVGL.PART_MAIN);
        ojo = caja(fondo, 80, 215, 6, 6, 0xffffff);
        LVGL.setRadius(ojo, 999, LVGL.PART_MAIN);
        pupila = caja(fondo, 82, 217, 3, 3, 0x111827);

        texto1 = lbl(root, 52, 150, "TOCA PARA VOLAR", LVGL.FONT_MONTSERRAT_14, 0xffffff);
        texto2 = lbl(root, 56, 180, "Evita las tuberias", LVGL.FONT_UNSCII_8, 0xeaf2ff);
        textoFin = lbl(root, 86, 260, "GAME OVER", LVGL.FONT_MONTSERRAT_18, 0xffffff);

        mejor = 12;
        reiniciar();
    }

    static void paso() {
        int i;
        if (fin == 1) return;
        contador++;
        vel = vel + 1;
        if (vel > 7) vel = 7;
        birdY = birdY + vel;
        if (birdY < 34) {
            birdY = 34;
            vel = 0;
        }
        LVGL.objSetPos(ave, 70, birdY);
        LVGL.objSetPos(ojo, 80, birdY + 5);
        LVGL.objSetPos(pupila, 82, birdY + 7);

        for (i = 0; i < 2; i++) {
            pipeX[i] = pipeX[i] - 2;
            if (pipeX[i] + 52 < 0) {
                pipeX[i] = 340;
                gapY[i] = 130 + (contador * 37) % 140;
                pasado[i] = 0;
            }
            if (pasado[i] == 0 && pipeX[i] + 52 < 70) {
                pasado[i] = 1;
                score = score + 1;
                if (score > mejor) mejor = score;
                marcador();
            }
        }
        placeTubos();

        if (birdY + 20 >= 418) {
            fin = 1;
        } else {
            for (i = 0; i < 2; i++) {
                if (70 + 20 > pipeX[i] && 70 < pipeX[i] + 52) {
                    if (birdY < gapY[i] || birdY + 20 > gapY[i] + 90) fin = 1;
                }
            }
        }
        if (fin == 1) {
            LVGL.objClearFlag(textoFin, LVGL.FLAG_HIDDEN);
        }
    }

    public static void tick(int h) {
        if (h == 0) {
            paso();
            return;
        }
        if (fin == 1) {
            reiniciar();
            return;
        }
        vel = -6;
        arranque = 1;
        LVGL.objAddFlag(texto1, LVGL.FLAG_HIDDEN);
        LVGL.objAddFlag(texto2, LVGL.FLAG_HIDDEN);
    }

    public static void destroy() {
        int i;
        for (i = 0; i < 8; i++) tubo[i] = 0;
        for (i = 0; i < 2; i++) {
            pipeX[i] = 0;
            gapY[i] = 0;
            pasado[i] = 0;
        }
        for (i = 0; i < 6; i++) nube[i] = 0;
        ave = 0;
        ojo = 0;
        pupila = 0;
        lblScore = 0;
        lblMejor = 0;
        texto1 = 0;
        texto2 = 0;
        textoFin = 0;
        birdY = 0;
        vel = 0;
        score = 0;
        mejor = 0;
        fin = 0;
        arranque = 0;
        contador = 0;
    }
}
