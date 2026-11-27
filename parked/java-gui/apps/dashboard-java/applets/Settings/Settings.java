import esp32p4.LVGL;
import esp32p4.Net;
import esp32p4.Power;

/**
 * Settings.class — replica de ui/app_settings.c adaptada a la JVM.
 *
 * Banner "Ajustes / Configuracion", titulo y secciones PANTALLA,
 * CONEXIONES, SONIDO y SISTEMA con filas Brillo, Tiempo de espera,
 * Wi-Fi, Bluetooth, Modo avion, Volumen y Bateria.  Toggles y sliders
 * decorativos: el brillo real no se toca.  tick(handle) cambia valores;
 * la bateria y el estado Wi-Fi inicial se leen de Power y Net.
 */
public class Settings {

    static final int C_TOP   = 0x121b2f;
    static final int C_BOT   = 0x0b1220;
    static final int C_TEXTO = 0xeaf2ff;
    static final int C_MUTED = 0x9fb3d1;
    static final int C_GRUPO = 0x1b2638;
    static final int C_GRPB  = 0x2a3344;
    static final int C_SEP   = 0x263145;
    static final int C_VERDE = 0x34d399;
    static final int C_GRIS  = 0x3a4557;
    static final int C_AZUL  = 0x4da3ff;

    static final int SL_W = 70;

    static String[] timeoutTxt = { "1 min", "2 min", "5 min", "10 min", "Nunca" };

    static int[] sub = new int[7];
    static int valTimeout;
    static int togWifi, togBt, togAir;
    static int knobWifi, knobBt, knobAir, ultimoKnob;
    static int fillBri, fillVol;

    static int bri, vol, timeoutI, bt, air, wifi;

    /* Burbujeo: registro el subarbol clicable y deduplico eventos. */
    static int[] clickH = new int[80];
    static int[] clickC = new int[80];
    static int nClick, ultimo;

    static void reg(int h, int code) {
        if (h != 0 && nClick < 80) {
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

    static void seccion(int root, int y, String t) {
        int s = caja(root, 12, y, 296, 12, 0x000000);
        LVGL.setBgOpa(s, 0, LVGL.PART_MAIN);
        lbl(s, 0, 0, t, LVGL.FONT_UNSCII_8, C_MUTED, 0);
    }

    static int grupo(int root, int y, int h) {
        int g = caja(root, 8, y, 304, h, C_GRUPO);
        LVGL.setRadius(g, 14, LVGL.PART_MAIN);
        LVGL.setBorderColor(g, C_GRPB, LVGL.PART_MAIN);
        LVGL.setBorderWidth(g, 1, LVGL.PART_MAIN);
        return g;
    }

    static int fila(int g, int id, int y, int icono, String letra,
                    String titulo, String texto) {
        int r = caja(g, 0, y, 304, 37, 0x000000);
        LVGL.setBgOpa(r, 0, LVGL.PART_MAIN);
        int sep = caja(r, 0, 36, 304, 1, C_SEP);
        LVGL.setBgOpa(sep, 200, LVGL.PART_MAIN);
        int ico = caja(r, 8, 4, 28, 28, icono);
        LVGL.setRadius(ico, 8, LVGL.PART_MAIN);
        LVGL.setBgOpa(ico, 160, LVGL.PART_MAIN);
        lbl(ico, 0, 7, letra, LVGL.FONT_UNSCII_8, C_TEXTO, 28);
        lbl(r, 44, 3, titulo, LVGL.FONT_MONTSERRAT_14, C_TEXTO, 0);
        sub[id] = lbl(r, 44, 20, texto, LVGL.FONT_UNSCII_8, C_MUTED, 0);
        return r;
    }

    static int slider(int row, int code, int pct) {
        int s = caja(row, 222, 16, SL_W, 5, 0x243144);
        LVGL.setRadius(s, 999, LVGL.PART_MAIN);
        int f = caja(s, 0, 0, SL_W * pct / 100, 5, C_AZUL);
        LVGL.setRadius(f, 999, LVGL.PART_MAIN);
        reg(s, code);
        reg(f, code);
        return f;
    }

    static int toggle(int row, int code, int on) {
        int t = caja(row, 250, 8, 34, 20, on == 1 ? C_VERDE : C_GRIS);
        LVGL.setRadius(t, 999, LVGL.PART_MAIN);
        int knob = caja(t, on == 1 ? 16 : 2, 2, 16, 16, 0xffffff);
        LVGL.setRadius(knob, 999, LVGL.PART_MAIN);
        reg(t, code);
        reg(knob, code);
        ultimoKnob = knob;
        return t;
    }

    static void ponerTog(int t, int knob, int on) {
        LVGL.setBgColor(t, on == 1 ? C_VERDE : C_GRIS, LVGL.PART_MAIN);
        LVGL.objSetPos(knob, on == 1 ? 16 : 2, 2);
    }

    /* ---------------- logica ----------------------------------------- */

    static void aplicarBrillo() {
        LVGL.objSetWidth(fillBri, SL_W * bri / 100);
        LVGL.labelSetText(sub[0], "Brillo " + bri + "%");
    }

    static void aplicarVol() {
        LVGL.objSetWidth(fillVol, SL_W * vol / 100);
        LVGL.labelSetText(sub[5], "Volumen " + vol + "%");
    }

    static void aplicarTimeout() {
        LVGL.labelSetText(valTimeout, timeoutTxt[timeoutI]);
    }

    static void actualizarWifi() {
        ponerTog(togWifi, knobWifi, wifi);
        if (wifi == 1) LVGL.labelSetText(sub[2], "Conectado");
        else LVGL.labelSetText(sub[2], "Desconectado");
    }

    static void bateria() {
        int pct = Power.percent();
        if (pct < 0) LVGL.labelSetText(sub[6], "No disponible");
        else LVGL.labelSetText(sub[6], pct + "%");
    }

    /* ---------------- contrato --------------------------------------- */

    public static void init(int root) {
        int i;
        nClick = 0;
        ultimo = -1;
        bri = 70;
        vol = 45;
        timeoutI = 1;
        bt = 1;
        air = 0;
        wifi = Net.isConnected();

        int bar = caja(root, 0, 0, 320, 34, C_TOP);
        LVGL.setBgOpa(bar, 200, LVGL.PART_MAIN);
        LVGL.setBorderColor(bar, 0x2a3344, LVGL.PART_MAIN);
        LVGL.setBorderWidth(bar, 1, LVGL.PART_MAIN);
        lbl(root, 10, 9, "Ajustes", LVGL.FONT_MONTSERRAT_14, C_TEXTO, 0);
        lbl(root, 220, 11, "Configuracion", LVGL.FONT_UNSCII_8, C_MUTED, 0);
        lbl(root, 14, 44, "Ajustes", LVGL.FONT_MONTSERRAT_18, C_TEXTO, 0);

        seccion(root, 74, "PANTALLA");
        int g = grupo(root, 86, 74);
        int r = fila(g, 0, 0, 0x2d5a8a, "B", "Brillo", "Brillo 70%");
        fillBri = slider(r, 1, bri);
        r = fila(g, 1, 37, 0x1d5c66, "T", "Tiempo de espera", "Apagar pantalla");
        valTimeout = lbl(r, 222, 13, timeoutTxt[timeoutI], LVGL.FONT_UNSCII_8,
                         C_MUTED, 72);
        reg(r, 2);
        reg(valTimeout, 2);

        seccion(root, 164, "CONEXIONES");
        g = grupo(root, 176, 111);
        r = fila(g, 2, 0, 0x1e6048, "W", "Wi-Fi", "Desconectado");
        togWifi = toggle(r, 3, wifi);
        knobWifi = ultimoKnob;
        r = fila(g, 3, 37, 0x2d5a8a, "B", "Bluetooth", "Activado");
        togBt = toggle(r, 4, bt);
        knobBt = ultimoKnob;
        r = fila(g, 4, 74, 0x7a4a20, "A", "Modo avion", "Desactivado");
        togAir = toggle(r, 5, air);
        knobAir = ultimoKnob;

        seccion(root, 291, "SONIDO");
        g = grupo(root, 303, 37);
        r = fila(g, 5, 0, 0x7a4a20, "V", "Volumen", "Volumen 45%");
        fillVol = slider(r, 6, vol);

        seccion(root, 344, "SISTEMA");
        g = grupo(root, 356, 37);
        r = fila(g, 6, 0, 0x1d5c66, "P", "Bateria", "0%");
        reg(r, 7);

        aplicarBrillo();
        aplicarVol();
        aplicarTimeout();
        actualizarWifi();
        bateria();
        LVGL.labelSetText(sub[3], bt == 1 ? "Activado" : "Desactivado");
        LVGL.labelSetText(sub[4], air == 1 ? "Activado" : "Desactivado");
    }

    public static void tick(int h) {
        if (h == 0) { ultimo = -1; return; }
        int code = codigo(h);
        if (code < 0 || code == ultimo) return;
        ultimo = code;
        if (code == 1) {
            bri += 10;
            if (bri > 100) bri = 0;
            aplicarBrillo();
        } else if (code == 2) {
            timeoutI++;
            if (timeoutI >= timeoutTxt.length) timeoutI = 0;
            aplicarTimeout();
        } else if (code == 3) {
            wifi = 1 - wifi;
            actualizarWifi();
        } else if (code == 4) {
            bt = 1 - bt;
            ponerTog(togBt, knobBt, bt);
            LVGL.labelSetText(sub[3], bt == 1 ? "Activado" : "Desactivado");
        } else if (code == 5) {
            air = 1 - air;
            ponerTog(togAir, knobAir, air);
            LVGL.labelSetText(sub[4], air == 1 ? "Activado" : "Desactivado");
        } else if (code == 6) {
            vol += 10;
            if (vol > 100) vol = 0;
            aplicarVol();
        } else if (code == 7) {
            bateria();
        }
    }

    public static void destroy() {
        nClick = 0;
        ultimo = -1;
        for (int i = 0; i < 7; i++) sub[i] = 0;
        valTimeout = 0;
        togWifi = 0;
        togBt = 0;
        togAir = 0;
        knobWifi = 0;
        knobBt = 0;
        knobAir = 0;
        fillBri = 0;
        fillVol = 0;
    }
}
