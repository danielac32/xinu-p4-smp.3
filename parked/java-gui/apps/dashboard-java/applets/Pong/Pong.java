import esp32p4.LVGL;

/**
 * Pong.class — replica de ui/app_pong.c.
 *
 * Banner "Pong / Primero a 11", marcador, cancha 292x304 con red
 * discontinua, dos palas, pelota y botones ARRIBA/ABAJO.  tick(0) mueve
 * la pelota y la pala de la CPU; tick(handle) mueve la pala del jugador.
 */
public class Pong {

    static final int C_BG_TOP  = 0x13263f;
    static final int C_BG_BOT  = 0x0b1220;
    static final int C_TEXTO   = 0xeaf2ff;
    static final int C_MUTED   = 0x9fb3d1;
    static final int C_ACC     = 0x4da3ff;
    static final int C_ACC2    = 0x6ee7b7;
    static final int C_BTN_BG  = 0x1a2433;
    static final int C_BTN_BD  = 0x202b3a;
    static final int C_COURT   = 0x0d1624;
    static final int C_COURTBD = 0x2a3444;
    static final int C_NET     = 0x8899aa;

    static final int CW = 292, CH = 304;
    static final int PW = 8, PH = 56, BW = 12;
    static final int P1X = 10, P2X = 274;
    static final int WIN = 11;

    static int ball, pad1, pad2, m1, m2, msg;
    static int btnUp, btnDown;
    static int bx, by, bdx, bdy, p1, p2, s1, s2, fin, pasos;

    /* Burbujeo: registro el subarbol de los botones y deduplico eventos. */
    static int[] clickH = new int[16];
    static int[] clickC = new int[16];
    static int nClick, ultimo;

    static void reg(int h, int code) {
        if (h != 0 && nClick < 16) {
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
        if (w != 0) {
            LVGL.objSetWidth(o, w);
            LVGL.objSetAlign(o, LVGL.ALIGN_CENTER);
        }
        return o;
    }

    /* ---------------- logica ----------------------------------------- */

    static void act() {
        LVGL.objSetPos(ball, bx, by);
        LVGL.objSetPos(pad1, P1X, p1);
        LVGL.objSetPos(pad2, P2X, p2);
        LVGL.labelSetText(m1, "" + s1);
        LVGL.labelSetText(m2, "" + s2);
    }

    static void nueva(int derecha) {
        bx = (CW - BW) / 2;
        by = 150;
        bdx = derecha == 1 ? 3 : -3;
        bdy = 2;
    }

    static void mover() {
        if (fin == 1) return;

        bx += bdx;
        by += bdy;

        if (by < 2) { by = 2; bdy = -bdy; }
        if (by > CH - BW - 2) { by = CH - BW - 2; bdy = -bdy; }

        /* pala izquierda (jugador) */
        if (bdx < 0 && bx >= P1X - BW && bx <= P1X + PW &&
            by + BW >= p1 && by <= p1 + PH) {
            bdx = -bdx;
            bx = P1X + PW + 1;
            int centro = p1 + PH / 2;
            bdy = (by + BW / 2 - centro) / 4;
            if (bdy == 0) bdy = 1;
        }

        /* pala derecha (CPU) */
        if (bdx > 0 && bx >= P2X - BW && bx <= P2X + PW &&
            by + BW >= p2 && by <= p2 + PH) {
            bdx = -bdx;
            bx = P2X - 1;
            int centro = p2 + PH / 2;
            bdy = (by + BW / 2 - centro) / 4;
            if (bdy == 0) bdy = -1;
        }

        if (bx < -BW) { s2++; nueva(1); }
        if (bx > CW) { s1++; nueva(0); }

        if (s1 >= WIN || s2 >= WIN) {
            fin = 1;
            LVGL.labelSetText(msg, s1 >= WIN ? "GANASTE" : "CPU GANA");
            LVGL.labelSetColor(msg, C_ACC2, LVGL.PART_MAIN);
        }

        /* IA: sigue el centro de la pelota con zona muerta pequena */
        int objetivo = by + BW / 2;
        if (p2 + PH / 2 < objetivo - 4) p2 += 3;
        else if (p2 + PH / 2 > objetivo + 4) p2 -= 3;
        if (p2 < 2) p2 = 2;
        if (p2 > CH - PH - 2) p2 = CH - PH - 2;

        act();
    }

    /* ---------------- contrato --------------------------------------- */

    public static void init(int root) {
        nClick = 0;
        ultimo = -1;
        pasos = 0;
        fin = 0;
        s1 = 0;
        s2 = 0;
        p1 = 90;
        p2 = 150;
        nueva(1);

        int bar = caja(root, 0, 0, 320, 34, C_BG_BOT);
        LVGL.setBgOpa(bar, 150, LVGL.PART_MAIN);
        LVGL.setBorderColor(bar, 0x1a2638, LVGL.PART_MAIN);
        LVGL.setBorderWidth(bar, 1, LVGL.PART_MAIN);
        lbl(root, 10, 9, "Pong", LVGL.FONT_MONTSERRAT_14, C_TEXTO, 0);
        lbl(root, 208, 11, "Primero a 11", LVGL.FONT_UNSCII_8, C_MUTED, 0);

        m1 = lbl(root, 110, 38, "0", LVGL.FONT_MONTSERRAT_26, C_TEXTO, 0);
        lbl(root, 152, 44, ":", LVGL.FONT_MONTSERRAT_18, C_ACC, 0);
        m2 = lbl(root, 172, 38, "0", LVGL.FONT_MONTSERRAT_26, C_TEXTO, 0);
        lbl(root, 120, 82, "TU", LVGL.FONT_UNSCII_8, C_MUTED, 0);
        lbl(root, 190, 82, "CPU", LVGL.FONT_UNSCII_8, C_MUTED, 0);

        int court = caja(root, 14, 96, CW, CH, C_COURT);
        LVGL.setRadius(court, 14, LVGL.PART_MAIN);
        LVGL.setBorderColor(court, C_COURTBD, LVGL.PART_MAIN);
        LVGL.setBorderWidth(court, 2, LVGL.PART_MAIN);

        for (int y = 10; y < CH - 10; y += 16) {
            int seg = caja(court, CW / 2 - 1, y, 2, 8, C_NET);
            LVGL.setBgOpa(seg, 150, LVGL.PART_MAIN);
        }

        pad1 = caja(court, P1X, p1, PW, PH, C_TEXTO);
        LVGL.setRadius(pad1, 4, LVGL.PART_MAIN);
        pad2 = caja(court, P2X, p2, PW, PH, C_ACC2);
        LVGL.setRadius(pad2, 4, LVGL.PART_MAIN);
        ball = caja(court, bx, by, BW, BW, 0xffffff);
        LVGL.setRadius(ball, 6, LVGL.PART_MAIN);
        msg = lbl(court, 60, CH / 2 - 12, "", LVGL.FONT_MONTSERRAT_18,
                  C_ACC2, 172);

        int ctr = caja(root, 14, 416, 292, 64, 0x000000);
        LVGL.setBgOpa(ctr, 0, LVGL.PART_MAIN);

        btnUp = LVGL.btnCreate(ctr);
        limpio(btnUp);
        LVGL.objSetPos(btnUp, 0, 8);
        LVGL.objSetSize(btnUp, 141, 48);
        LVGL.setRadius(btnUp, 12, LVGL.PART_MAIN);
        LVGL.setBgColor(btnUp, C_BTN_BG, LVGL.PART_MAIN);
        LVGL.setBorderColor(btnUp, C_BTN_BD, LVGL.PART_MAIN);
        LVGL.setBorderWidth(btnUp, 1, LVGL.PART_MAIN);
        int lu = lbl(btnUp, 0, 12, "^", LVGL.FONT_MONTSERRAT_18, C_TEXTO, 141);
        reg(btnUp, 1);
        reg(lu, 1);

        btnDown = LVGL.btnCreate(ctr);
        limpio(btnDown);
        LVGL.objSetPos(btnDown, 151, 8);
        LVGL.objSetSize(btnDown, 141, 48);
        LVGL.setRadius(btnDown, 12, LVGL.PART_MAIN);
        LVGL.setBgColor(btnDown, C_BTN_BG, LVGL.PART_MAIN);
        LVGL.setBorderColor(btnDown, C_BTN_BD, LVGL.PART_MAIN);
        LVGL.setBorderWidth(btnDown, 1, LVGL.PART_MAIN);
        int ld = lbl(btnDown, 0, 12, "v", LVGL.FONT_MONTSERRAT_18, C_TEXTO, 141);
        reg(btnDown, 2);
        reg(ld, 2);

        act();
    }

    public static void tick(int h) {
        if (h == 0) {
            ultimo = -1;
            pasos++;
            if (pasos % 2 == 0) mover();
            return;
        }
        int code = codigo(h);
        if (code < 0 || code == ultimo || fin == 1) return;
        ultimo = code;
        p1 += (code == 1) ? -10 : 10;
        if (p1 < 2) p1 = 2;
        if (p1 > CH - PH - 2) p1 = CH - PH - 2;
        act();
    }

    public static void destroy() {
        nClick = 0;
        ultimo = -1;
        ball = 0;
        pad1 = 0;
        pad2 = 0;
        m1 = 0;
        m2 = 0;
        msg = 0;
        btnUp = 0;
        btnDown = 0;
        pasos = 0;
        fin = 0;
        s1 = 0;
        s2 = 0;
    }
}
