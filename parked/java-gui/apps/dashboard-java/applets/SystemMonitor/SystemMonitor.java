import esp32p4.HW;
import esp32p4.LVGL;
import esp32p4.Net;
import esp32p4.Power;
import esp32p4.Sys;

/**
 * SystemMonitor.class — applet del dashboard.
 *
 * Cuatro anillos simulados, barras de recursos (Wi-Fi y bateria reales) y
 * lista de procesos.  Solo se repinta cada 50 llamadas a tick(0).
 */
public class SystemMonitor {

    static final int C_TEXT = 0xeaf2ff;
    static final int C_MUT  = 0x9fb3d1;
    static final int C_PAN  = 0x121d31;
    static final int C_BD   = 0x24334c;
    static final int C_TRACK = 0x253349;

    static final String[] TIT = { "CPU", "SRAM", "CPU 1", "BATERIA" };
    static final String[] RES = { "CPU", "SRAM", "PSRAM", "Wi-Fi" };
    static final String[] PROC = {
        "dashboard", "lvglui", "jvm", "httpd", "wifi"
    };

    static int[] ringOut = new int[4];
    static int[] ringIn = new int[4];
    static int[] ringLbl = new int[4];
    static int[] resFill = new int[4];
    static int[] resLbl = new int[4];
    static int[] procVal = new int[5];
    static int wifiLbl, uptimeLbl, barLbl;

    static int cnt;
    static int[] valor = new int[4];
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

    static int colorVal(int v) {
        if (v >= 80) return 0xff4d6d;
        if (v >= 55) return 0xf5a524;
        return 0x38d39f;
    }

    /* ---------------- datos ------------------------------------------ */

    static void actualizar() {
        valor[0] = 18 + (cnt * 7) % 66;
        valor[1] = 32 + (cnt * 3) % 48;
        valor[2] = 12 + (cnt * 11) % 58;
        int bat = Power.percent();
        if (bat < 0) bat = 0;
        if (bat > 100) bat = 100;
        valor[3] = bat;

        for (int i = 0; i < 4; i++) {
            int c = colorVal(valor[i]);
            LVGL.setBorderColor(ringOut[i], c, LVGL.PART_MAIN);
            LVGL.setBgColor(ringIn[i], c, LVGL.PART_MAIN);
            LVGL.labelSetText(ringLbl[i], "" + valor[i] + "%");
            LVGL.labelSetText(resLbl[i], "" + valor[i] + "%");
        }

        /* PSRAM y Wi-Fi se calculan aparte de los anillos */
        int psram = 40 + (cnt * 5) % 45;
        int q = Net.signalQuality();
        if (q < 0) q = 0;
        if (q > 100) q = 100;
        LVGL.labelSetText(resLbl[2], "" + psram + "%");
        LVGL.labelSetText(resLbl[3], "" + q + "%");
        LVGL.objSetWidth(resFill[2], psram * 190 / 100 + 1);
        LVGL.objSetWidth(resFill[3], q * 190 / 100 + 1);

        String ip = Net.ip();
        if (ip != null && ip.length() > 4 && ip.indexOf("0.0.0.0") != 0) {
            LVGL.labelSetText(barLbl, "Wi-Fi: " + ip);
        } else {
            LVGL.labelSetText(barLbl, "Wi-Fi: sin red");
        }

        for (int i = 0; i < 5; i++) {
            int v = 2 + (cnt + i * 17) % 22;
            LVGL.labelSetText(procVal[i], "" + v + "%");
        }
        LVGL.labelSetText(uptimeLbl, Sys.uptimeText());
        LVGL.labelSetText(resLbl[0], "" + valor[0] + "%");
        LVGL.labelSetText(resLbl[1], "" + valor[1] + "%");
        LVGL.objSetWidth(resFill[0], valor[0] * 190 / 100 + 1);
        LVGL.objSetWidth(resFill[1], valor[1] * 190 / 100 + 1);
    }

    /* ---------------- contrato --------------------------------------- */

    public static void init(int root) {
        caja(root, 0, 0, 320, 480, 0x0b1220);

        lbl(root, 10, 6, "Monitor del sistema", LVGL.FONT_MONTSERRAT_18, C_TEXT);
        uptimeLbl = lbl(root, 10, 30, "0:00:00", LVGL.FONT_UNSCII_8, C_MUT);
        barLbl = lbl(root, 150, 30, "Wi-Fi: sin red", LVGL.FONT_UNSCII_8, C_MUT);

        /* cuatro tarjetas con anillo */
        for (int i = 0; i < 4; i++) {
            int col = i % 2;
            int row = i / 2;
            int x = 6 + col * 156;
            int y = 52 + row * 106;
            caja(root, x, y, 152, 100, C_PAN);
            lbl(root, x + 8, y + 4, TIT[i], LVGL.FONT_UNSCII_8, C_MUT);

            ringOut[i] = caja(root, x + 36, y + 18, 80, 80, C_PAN);
            LVGL.setRadius(ringOut[i], 999, LVGL.PART_MAIN);
            LVGL.setBgOpa(ringOut[i], 0, LVGL.PART_MAIN);
            LVGL.setBorderColor(ringOut[i], 0x38d39f, LVGL.PART_MAIN);
            LVGL.setBorderWidth(ringOut[i], 4, LVGL.PART_MAIN);

            ringIn[i] = caja(ringOut[i], 12, 12, 56, 56, 0x38d39f);
            LVGL.setRadius(ringIn[i], 999, LVGL.PART_MAIN);

            ringLbl[i] = lbl(ringOut[i], 0, 0, "0%", LVGL.FONT_MONTSERRAT_14, 0x07111f);
            LVGL.objSetAlign(ringLbl[i], LVGL.ALIGN_CENTER);
        }

        /* recursos */
        lbl(root, 8, 266, "RECURSOS", LVGL.FONT_MONTSERRAT_14, C_TEXT);
        for (int i = 0; i < 4; i++) {
            int y = 294 + i * 17;
            lbl(root, 8, y, RES[i], LVGL.FONT_UNSCII_8, C_MUT);
            caja(root, 88, y, 190, 8, C_TRACK);
            resFill[i] = caja(root, 89, y + 1, 10, 6, 0x4da3ff);
            resLbl[i] = lbl(root, 284, y - 3, "0%", LVGL.FONT_UNSCII_8, C_TEXT);
            LVGL.objSetWidth(resLbl[i], 34);
        }

        /* procesos */
        lbl(root, 8, 368, "PROCESOS ACTIVOS", LVGL.FONT_MONTSERRAT_14, C_TEXT);
        for (int i = 0; i < 5; i++) {
            int y = 394 + i * 15;
            caja(root, 6, y - 2, 308, 13, i % 2 == 0 ? C_PAN : 0x0f1828);
            lbl(root, 12, y, PROC[i], LVGL.FONT_UNSCII_8, C_TEXT);
            procVal[i] = lbl(root, 270, y, "0%", LVGL.FONT_UNSCII_8, C_MUT);
        }

        cnt = 1;
        actualizar();
    }

    public static void tick(int h) {
        if (h != 0) {
            /* una pulsacion LVGL llega una vez por cada ancestor */
            int ahora = HW.millis();
            if (h == ultimoH && ahora - ultimoMs < 220) return;
            ultimoH = h;
            ultimoMs = ahora;
            actualizar();
            return;
        }
        cnt++;
        if (cnt % 50 == 0) actualizar();
    }

    public static void destroy() {
        cnt = 0;
    }
}
