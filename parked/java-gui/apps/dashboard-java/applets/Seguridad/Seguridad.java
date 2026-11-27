import esp32p4.LVGL;
import esp32p4.Net;

/**
 * Seguridad.class — replica de ui/app_seguridad.c adaptada a la JVM.
 *
 * Sin banner: estado de conexion real (Net.isConnected/Net.ip), RSSI leido
 * con Net.signalQuality(), ARM/CAL/RX simulados, cabecera SENSOR/ESTADO/CNT
 * y seis tarjetas PIR con MOVIMIENTO o reposo y su contador.
 * tick(0) refresca los datos cada 50 llamadas; tick(handle) no hace nada.
 */
public class Seguridad {

    static final int C_FONDO  = 0x0b1220;
    static final int C_TEXTO  = 0xe5e7eb;
    static final int C_MUTED  = 0x94a3b8;
    static final int C_OK     = 0x22c55e;
    static final int C_OFF    = 0xef4444;
    static final int C_MOV    = 0xf97316;
    static final int C_REPOSO = 0x3b82f6;
    static final int C_CARD   = 0x16213a;

    static int connL, ipL, modoL;
    static int[] zonaL = new int[6];
    static int[] estadoL = new int[6];
    static int[] cntL = new int[6];
    static int[] alarmaL = new int[6];

    static int pasos, armado, calibrando, rxSeg, semilla;
    static int[] zonas = new int[6];
    static int[] cnt = new int[6];
    static int[] alarma = new int[6];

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

    /* ---------------- datos ------------------------------------------ */

    static void actualizar() {
        int up = Net.isConnected();
        String ip = Net.ip();
        int i;
        int rssi = Net.signalQuality();

        if (up == 1) {
            LVGL.labelSetText(connL, "CONEXION OK");
            LVGL.labelSetColor(connL, C_OK, LVGL.PART_MAIN);
            if (ip != null && ip.length() > 0)
                LVGL.labelSetText(ipL, "IP: " + ip);
            else
                LVGL.labelSetText(ipL, "IP: dhcp...");
        } else {
            LVGL.labelSetText(connL, "SIN CONEXION");
            LVGL.labelSetColor(connL, C_OFF, LVGL.PART_MAIN);
            LVGL.labelSetText(ipL, "buscando pir1...");
        }

        LVGL.labelSetText(modoL, "RSSI " + rssi + " ARM "
            + (armado == 1 ? "SI" : "NO") + " CAL "
            + (calibrando == 1 ? "SI" : "NO") + " RX " + rxSeg + "s SRV");

        for (i = 0; i < 6; i++) {
            LVGL.labelSetText(estadoL[i], zonas[i] == 1 ? "MOVIMIENTO" : "reposo");
            LVGL.labelSetColor(estadoL[i], zonas[i] == 1 ? C_MOV : C_REPOSO,
                               LVGL.PART_MAIN);
            LVGL.labelSetText(cntL[i], "cnt=" + cnt[i]);
            if (alarma[i] > 0)
                LVGL.labelSetText(alarmaL[i], "" + (alarma[i] / 60) + ":"
                    + (alarma[i] % 60));
            else
                LVGL.labelSetText(alarmaL[i], "-");
        }
    }

    static void simular() {
        int i;
        rxSeg++;
        armado = (rxSeg / 8) % 2;
        calibrando = (rxSeg / 20) % 2;
        for (i = 0; i < 6; i++) {
            semilla = semilla * 1103515245 + 12345;
            zonas[i] = ((semilla >>> 20) + i) % 4 == 0 ? 1 : 0;
            if (zonas[i] == 1) {
                cnt[i]++;
                if (alarma[i] == 0) alarma[i] = 180;
            } else if (alarma[i] > 0) {
                alarma[i]--;
            }
        }
        actualizar();
    }

    /* ---------------- contrato --------------------------------------- */

    public static void init(int root) {
        int i, y;
        pasos = 0;
        rxSeg = 0;
        armado = 0;
        calibrando = 1;
        semilla = 7;
        for (i = 0; i < 6; i++) {
            zonas[i] = 0;
            cnt[i] = 0;
            alarma[i] = 0;
        }

        connL = lbl(root, 12, 8, "SIN CONEXION", LVGL.FONT_MONTSERRAT_14, C_OFF);
        ipL = lbl(root, 12, 28, "buscando pir1...", LVGL.FONT_UNSCII_8, C_MUTED);
        modoL = lbl(root, 12, 44, "RSSI 0 ARM NO CAL SI RX 0s SRV",
                    LVGL.FONT_UNSCII_8, C_MUTED);

        lbl(root, 12, 66, "SENSOR", LVGL.FONT_UNSCII_8, C_MUTED);
        lbl(root, 100, 66, "ESTADO", LVGL.FONT_UNSCII_8, C_MUTED);
        lbl(root, 232, 66, "CNT", LVGL.FONT_UNSCII_8, C_MUTED);

        y = 84;
        for (i = 0; i < 6; i++) {
            caja(root, 8, y, 304, 48, C_CARD);
            zonaL[i] = lbl(root, 16, y + 8, "PIR " + (i + 1),
                           LVGL.FONT_MONTSERRAT_14, C_TEXTO);
            estadoL[i] = lbl(root, 100, y + 8, "reposo",
                             LVGL.FONT_MONTSERRAT_14, C_REPOSO);
            cntL[i] = lbl(root, 232, y + 6, "cnt=0",
                          LVGL.FONT_UNSCII_8, C_TEXTO);
            alarmaL[i] = lbl(root, 232, y + 24, "-",
                             LVGL.FONT_UNSCII_8, C_MUTED);
            y += 52;
        }

        actualizar();
    }

    public static void tick(int h) {
        if (h == 0) {
            pasos++;
            if (pasos % 50 == 0) simular();
        }
    }

    public static void destroy() {
        connL = 0;
        ipL = 0;
        modoL = 0;
        for (int i = 0; i < 6; i++) {
            zonaL[i] = 0;
            estadoL[i] = 0;
            cntL[i] = 0;
            alarmaL[i] = 0;
        }
        pasos = 0;
    }
}
