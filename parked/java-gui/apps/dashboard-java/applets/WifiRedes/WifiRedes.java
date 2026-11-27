import esp32p4.HW;
import esp32p4.LVGL;
import esp32p4.Net;

/**
 * WifiRedes.class — applet del dashboard.
 *
 * Lista simulada de redes, panel de clave y estado final leido de Net.ip().
 * El escaneo es local: no hay API de WiFi desde Java todavia.
 */
public class WifiRedes {

    static final int C_TEXT = 0xeaf2ff;
    static final int C_MUT  = 0x9fb3d1;
    static final int C_PAN  = 0x121d31;
    static final int C_BD   = 0x24334c;
    static final int C_ACC  = 0x4da3ff;

    static final String[] SSID = {
        "HomeNet-2.4G", "Fibra_5G", "CoffeeShop",
        "Movistar_1234", "TP-LINK_A7", "Invitados"
    };
    static final String[] DET = {
        "Seguro - 72%", "Seguro - 58%", "Abierta - 34%",
        "Seguro - 46%", "WPA2 - 88%", "Abierta - 25%"
    };
    static final int[] ICON = {
        0x3b82f6, 0x8b5cf6, 0xf59e0b, 0x10b981, 0x06b6d4, 0xef4444
    };

    static int[] fila = new int[6];
    static int[] filaIcon = new int[6];
    static int[] filaIconLbl = new int[6];
    static int[] filaSsid = new int[6];
    static int[] filaDet = new int[6];

    static int btnScan, btnScanLbl;
    static int btnCon, btnConLbl, btnCan, btnCanLbl;
    static int panel, panelSsid, panelClave;
    static int lblEstado;
    static int sel = -1;
    static int ultimoLbl;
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
        ultimoLbl = lbl(b, 0, 0, s, LVGL.FONT_MONTSERRAT_14, C_TEXT);
        LVGL.objSetAlign(ultimoLbl, LVGL.ALIGN_CENTER);
        return b;
    }

    static int idBoton(int h) {
        for (int i = 0; i < 6; i++) {
            if (h == fila[i] || h == filaIcon[i] || h == filaIconLbl[i]
                    || h == filaSsid[i] || h == filaDet[i]) return i;
        }
        if (h == btnScan || h == btnScanLbl) return 6;
        if (h == btnCon || h == btnConLbl) return 7;
        if (h == btnCan || h == btnCanLbl) return 8;
        return -1;
    }

    /* ---------------- panel ------------------------------------------ */

    static void abrirPanel(int i) {
        sel = i;
        LVGL.labelSetText(panelSsid, "Red: " + SSID[i]);
        LVGL.labelSetText(panelClave, "........");
        LVGL.objClearFlag(panel, LVGL.FLAG_HIDDEN);
    }

    static void cerrarPanel() {
        LVGL.objAddFlag(panel, LVGL.FLAG_HIDDEN);
    }

    /* ---------------- contrato --------------------------------------- */

    public static void init(int root) {
        caja(root, 0, 0, 320, 480, 0x0b1220);

        lbl(root, 10, 6, "Wi-Fi", LVGL.FONT_MONTSERRAT_18, C_TEXT);
        lblEstado = lbl(root, 10, 34, "Buscando redes...", LVGL.FONT_UNSCII_8, C_MUT);

        /* seis filas de redes */
        for (int i = 0; i < 6; i++) {
            int y = 82 + i * 48;
            fila[i] = LVGL.btnCreate(root);
            limpio(fila[i]);
            LVGL.objSetPos(fila[i], 6, y);
            LVGL.objSetSize(fila[i], 308, 42);
            LVGL.setRadius(fila[i], 10, LVGL.PART_MAIN);
            LVGL.setBgColor(fila[i], 0x111c2e, LVGL.PART_MAIN);
            LVGL.setBgOpa(fila[i], 255, LVGL.PART_MAIN);
            LVGL.setBorderColor(fila[i], C_BD, LVGL.PART_MAIN);
            LVGL.setBorderWidth(fila[i], 1, LVGL.PART_MAIN);

            filaIcon[i] = caja(fila[i], 6, 7, 28, 28, ICON[i]);
            LVGL.setRadius(filaIcon[i], 8, LVGL.PART_MAIN);
            filaIconLbl[i] = lbl(filaIcon[i], 0, 0, "W", LVGL.FONT_MONTSERRAT_14, C_TEXT);
            LVGL.objSetAlign(filaIconLbl[i], LVGL.ALIGN_CENTER);
            filaSsid[i] = lbl(fila[i], 40, 4, SSID[i], LVGL.FONT_MONTSERRAT_14, C_TEXT);
            filaDet[i] = lbl(fila[i], 40, 23, DET[i], LVGL.FONT_UNSCII_8, C_MUT);
        }

        btnScan = boton(root, 6, 374, 308, 32, "Escanear", 0x1b2a42);
        btnScanLbl = ultimoLbl;

        /* panel de clave (encima de la lista, oculto al inicio) */
        panel = caja(root, 4, 76, 312, 330, C_PAN);
        LVGL.setRadius(panel, 12, LVGL.PART_MAIN);
        LVGL.setBorderColor(panel, 0x35507a, LVGL.PART_MAIN);
        LVGL.setBorderWidth(panel, 1, LVGL.PART_MAIN);
        lbl(panel, 12, 10, "Conectar a red", LVGL.FONT_MONTSERRAT_18, C_TEXT);
        panelSsid = lbl(panel, 12, 44, "Red: --", LVGL.FONT_MONTSERRAT_14, C_ACC);
        lbl(panel, 12, 82, "Clave de red", LVGL.FONT_UNSCII_8, C_MUT);
        panelClave = lbl(panel, 12, 102, "........", LVGL.FONT_MONTSERRAT_18, C_TEXT);
        btnCon = boton(panel, 12, 156, 138, 36, "Conectar", 0x2563eb);
        btnConLbl = ultimoLbl;
        btnCan = boton(panel, 162, 156, 138, 36, "Cancelar", 0x1b2a42);
        btnCanLbl = ultimoLbl;
        LVGL.objAddFlag(panel, LVGL.FLAG_HIDDEN);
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

        if (id < 6) {
            abrirPanel(id);
        } else if (id == 6) {
            LVGL.labelSetText(lblEstado, "Buscando redes...");
            LVGL.labelSetText(lblEstado, "6 redes encontradas");
        } else if (id == 7) {
            if (sel < 0) return;
            cerrarPanel();
            String ip = Net.ip();
            if (ip != null && ip.length() > 4 && ip.indexOf("0.0.0.0") != 0) {
                LVGL.labelSetText(lblEstado, "Conectado a " + SSID[sel] + " | IP: " + ip);
            } else {
                LVGL.labelSetText(lblEstado, "Conectado a " + SSID[sel] + " | IP: sin asignar");
            }
        } else if (id == 8) {
            cerrarPanel();
            LVGL.labelSetText(lblEstado, "Conexion cancelada");
        }
    }

    public static void destroy() {
        sel = -1;
    }
}
