import esp32p4.HW;
import esp32p4.IO;
import esp32p4.LVGL;
import esp32p4.Net;
import esp32p4.Power;
import esp32p4.Sys;

/**
 * Réplica del dashboard de ui/ escrita en Java sobre el JVM del kernel.
 *
 * La geometría, paleta, páginas, drawer y footer son las mismas que
 * ui/ui_dashboard.c.  La diferencia es que los datos caros (RSSI, hora de red,
 * batería) se leen desde la hebra Java y el repintado se hace con natives
 * LVGL que toman lvgl_lock().  NINGUN native llama a LVGL_CTRL_TICK/TASK:
 * el refresco lo sigue haciendo la hebra lvglui de Xinu.
 */
public class UiDashboard {

    /* ---------------- paleta (RGB565, igual que ui_dashboard.c) -------- */
    static final int C_BG      = 0x0b1220;
    static final int C_BG2     = 0x121b2f;
    static final int C_TEXT    = 0xeaf2ff;
    static final int C_MUTED   = 0x9fb3d1;
    static final int C_ACCENT  = 0x4da3ff;
    static final int C_ACCENT2 = 0x6ee7b7;
    static final int C_PANELBG = 0x0f1828;
    static final int C_CARD    = 0x1a2740;
    static final int C_CARD_BD = 0x243349;

    static final int[] ICON_LIGHT = {
        0x64748b, 0x3b82f6, 0x10b981, 0xf59e0b, 0xec4899,
        0x8b5cf6, 0x06b6d4, 0xef4444, 0x84cc16, 0x6366f1
    };
    static final int[] ICON_DARK = {
        0x475569, 0x2563eb, 0x059669, 0xd97706, 0xdb2777,
        0x7c3aed, 0x0891b2, 0xdc2626, 0x65a30d, 0x4f46e5
    };

    /* Nombres e símbolos en el MISMO orden que ui/ui_apps.c. */
    static final String[] NOMBRES = {
        "2048", "breakout", "calculadora-cientifica", "calculadora-graficadora",
        "camara", "chess", "clima", "flappy-bird", "gestor-archivos",
        "grabadora-voz", "notas", "photos", "pong", "reproductor-musica",
        "seguridad", "settings", "sistema-solar", "snake", "supernova",
        "system-monitor", "tetris", "tictactoe", "tasas-cambio", "wifi-redes"
    };
    static final String[] CLASES = {
        "App2048", "Breakout", "CalcCientifica", "CalcGraficadora",
        "Camara", "Chess", "Clima", "FlappyBird", "GestorArchivos",
        "GrabadoraVoz", "Notas", "Photos", "Pong", "ReproductorMusica",
        "Seguridad", "Settings", "SistemaSolar", "Snake", "Supernova",
        "SystemMonitor", "Tetris", "Tictactoe", "TasasCambio", "WifiRedes"
    };
    static final String[] ICONOS = {
        "\uF1B2", "\uF1D8", "\uF0CE", "\uF0CE", "\uF083", "\uF0C5",
        "\uF0C2", "\uF1B3", "\uF07C", "\uF001", "\uF15C", "\uF03E",
        "\uF1D8", "\uF001", "\uF055", "\uF013", "\uF0AC", "\uF1D8",
        "\uF135", "\uF0E4", "\uF1D8", "\uF0C5", "\uF0D0", "\uF1EB"
    };

    static final int NAPPS = NOMBRES.length;
    static final int N_PAGINAS = (NAPPS + 10) / 11;   /* 24 -> 3 */

    /* ---------------- estado ------------------------------------------ */
    static int scr;
    static int[] pages     = new int[N_PAGINAS];
    static int[] dots      = new int[N_PAGINAS];
    static int[] dotHalos  = new int[N_PAGINAS];
    static int paginaActual;
    static int drawer, overlay, tirador;

    static int bannerHora, bannerFecha, bannerUptime;
    static int wifiPillLbl, wifiState, wifiIpLbl;
    static int[] wifiBars = new int[4];
    static int bateriaPillLbl, bateriaDrawerLbl, bateriaBarFill;

    static int[] appBtns = new int[NAPPS];

    static int[] appIds = new int[NAPPS];
    static int appRoot;
    static int appActual = -1;

    static int x0, y0, x1, y1;
    static boolean tocando;

    static int ultimoWifi, ultimoBateria, ultimoReloj, ultimoRssi;
    static int wifiQ = -1;

    /* ---------------- helpers ----------------------------------------- */

    static void despojar(int obj) {
        LVGL.objRemoveStyleAll(obj);
        LVGL.objClearFlag(obj, LVGL.FLAG_SCROLLABLE);
        LVGL.objAddFlag(obj, LVGL.FLAG_EVENT_BUBBLE);
    }

    static int lbl(int parent, int x, int y, String txt, int font, int color) {
        int o = LVGL.labelCreate(parent);
        despojar(o);
        LVGL.objSetPos(o, x, y);
        LVGL.labelSetFont(o, font);
        LVGL.labelSetColor(o, color, LVGL.PART_MAIN);
        LVGL.labelSetText(o, txt);
        return o;
    }

    static void brillo(int parent, int x, int y, int color) {
        int[] sizes = { 180, 132, 88, 46 };
        int[] opas  = { 16, 24, 34, 46 };
        for (int i = 0; i < sizes.length; i++) {
            int o = LVGL.objCreate(parent);
            despojar(o);
            LVGL.objSetSize(o, sizes[i], sizes[i]);
            LVGL.objSetPos(o, x - sizes[i] / 2, y - sizes[i] / 2);
            LVGL.setRadius(o, 999, LVGL.PART_MAIN);
            LVGL.setBgColor(o, color, LVGL.PART_MAIN);
            LVGL.setBgOpa(o, opas[i], LVGL.PART_MAIN);
        }
    }

    /* ---------------- statusbar --------------------------------------- */

    static void crearStatusbar(int parent) {
        int bar = LVGL.objCreate(parent);
        despojar(bar);
        LVGL.objSetPos(bar, 0, 0);
        LVGL.objSetSize(bar, 320, 34);
        LVGL.setBgColor(bar, 0x1c2740, LVGL.PART_MAIN);
        LVGL.setBgOpa(bar, 255, LVGL.PART_MAIN);
        LVGL.setBorderColor(bar, 0x1f2b3f, LVGL.PART_MAIN);
        LVGL.setBorderWidth(bar, 1, LVGL.PART_MAIN);

        bannerHora   = lbl(bar, 10, 1,  "--:-- --", LVGL.FONT_MONTSERRAT_14, C_TEXT);
        bannerFecha  = lbl(bar, 10, 18, "-- ---",   LVGL.FONT_UNSCII_8,     C_MUTED);
        lbl(bar, 92, 12, "UP", LVGL.FONT_UNSCII_8, 0x8fa3c8);
        bannerUptime = lbl(bar, 112, 12, "0:00:00", LVGL.FONT_UNSCII_8, 0x8fa3c8);
        LVGL.objSetWidth(bannerUptime, 64);
        LVGL.labelSetAlign(bannerUptime, LVGL.ALIGN_RIGHT_MID);

        int pillWifi = LVGL.objCreate(bar);
        despojar(pillWifi);
        LVGL.objSetPos(pillWifi, 180, 7);
        LVGL.objSetSize(pillWifi, 64, 20);
        LVGL.setRadius(pillWifi, 999, LVGL.PART_MAIN);
        LVGL.setBgColor(pillWifi, 0x20304a, LVGL.PART_MAIN);
        wifiPillLbl = lbl(pillWifi, 0, 0, "\uF1EB --", LVGL.FONT_MONTSERRAT_14, C_ACCENT2);
        LVGL.objSetAlign(wifiPillLbl, LVGL.ALIGN_CENTER);

        int pillBat = LVGL.objCreate(bar);
        despojar(pillBat);
        LVGL.objSetPos(pillBat, 248, 7);
        LVGL.objSetSize(pillBat, 64, 20);
        LVGL.setRadius(pillBat, 999, LVGL.PART_MAIN);
        LVGL.setBgColor(pillBat, 0x20304a, LVGL.PART_MAIN);
        bateriaPillLbl = lbl(pillBat, 0, 0, "\uF100 0%", LVGL.FONT_MONTSERRAT_14, C_ACCENT2);
        LVGL.objSetAlign(bateriaPillLbl, LVGL.ALIGN_CENTER);
    }

    /* ---------------- páginas de apps --------------------------------- */

    static void crearPagina(int parent, int idx) {
        int p = LVGL.objCreate(parent);
        despojar(p);
        LVGL.objSetPos(p, 0, 34);
        LVGL.objSetSize(p, 320, 416);
        pages[idx] = p;

        lbl(p, 8, 4, "", LVGL.FONT_UNSCII_8, C_MUTED);
        int num = lbl(p, 252, 4, "Pagina " + (idx + 1), LVGL.FONT_UNSCII_8, C_MUTED);
        LVGL.objSetWidth(num, 60);
        LVGL.labelSetAlign(num, LVGL.ALIGN_RIGHT_MID);

        int first = idx * 11;
        int count = NAPPS - first;
        if (count > 11) count = 11;
        for (int g = 0; g < count; g++) {
            int global = first + g;
            int col = g % 4;
            int row = g / 4;
            int x = 7 + col * 78;
            int y = 24 + row * 75;

            int btn = LVGL.btnCreate(p);
            despojar(btn);
            LVGL.objSetPos(btn, x, y);
            LVGL.objSetSize(btn, 72, 72);
            LVGL.setRadius(btn, 12, LVGL.PART_MAIN);
            LVGL.setBgColor(btn, 0x09101e, LVGL.PART_MAIN);
            LVGL.setBorderColor(btn, 0x1e2a40, LVGL.PART_MAIN);
            LVGL.setBorderWidth(btn, 1, LVGL.PART_MAIN);
            LVGL.setPadAll(btn, 4, LVGL.PART_MAIN);
            appBtns[global] = btn;

            int icon = LVGL.objCreate(btn);
            despojar(icon);
            LVGL.objSetSize(icon, 30, 30);
            LVGL.objSetAlign(icon, LVGL.ALIGN_TOP_MID);
            LVGL.setRadius(icon, 9, LVGL.PART_MAIN);
            LVGL.setBgColor(icon, ICON_DARK[global % 10], LVGL.PART_MAIN);
            LVGL.setBgOpa(icon, 255, LVGL.PART_MAIN);
            int simbolo = lbl(icon, 0, 0, ICONOS[global], LVGL.FONT_MONTSERRAT_14, C_TEXT);
            LVGL.objSetAlign(simbolo, LVGL.ALIGN_CENTER);

            int nombre = lbl(btn, 0, 0, NOMBRES[global], LVGL.FONT_UNSCII_8, 0xd9e7ff);
            LVGL.objSetWidth(nombre, 64);
            LVGL.objSetAlign(nombre, LVGL.ALIGN_BOTTOM_MID);
            LVGL.labelSetLongMode(nombre, LVGL.LABEL_LONG_DOT);
        }

        lbl(p, 8, 398, "", LVGL.FONT_UNSCII_8, 0x66748f);
    }

    /* ---------------- drawer ------------------------------------------ */

    static int widget(int parent, int x, int y, int w, int h, String titulo) {
        int o = LVGL.objCreate(parent);
        despojar(o);
        LVGL.objSetPos(o, x, y);
        LVGL.objSetSize(o, w, h);
        LVGL.setRadius(o, 12, LVGL.PART_MAIN);
        LVGL.setBgColor(o, C_CARD, LVGL.PART_MAIN);
        LVGL.setBorderColor(o, C_CARD_BD, LVGL.PART_MAIN);
        LVGL.setBorderWidth(o, 1, LVGL.PART_MAIN);
        LVGL.setPadAll(o, 8, LVGL.PART_MAIN);
        lbl(o, 0, 0, titulo, LVGL.FONT_MONTSERRAT_14, C_TEXT);
        return o;
    }

    static int barra(int parent, int x, int y, int w, int color) {
        int track = LVGL.objCreate(parent);
        despojar(track);
        LVGL.objSetPos(track, x, y);
        LVGL.objSetSize(track, w, 8);
        LVGL.setRadius(track, 999, LVGL.PART_MAIN);
        LVGL.setBgColor(track, 0x253349, LVGL.PART_MAIN);
        int fill = LVGL.objCreate(track);
        despojar(fill);
        LVGL.objSetSize(fill, w, 8);
        LVGL.setRadius(fill, 999, LVGL.PART_MAIN);
        LVGL.setBgColor(fill, color, LVGL.PART_MAIN);
        return fill;
    }

    static void quick(int parent, int x, int y, String nombre, String valor, int color) {
        int q = LVGL.objCreate(parent);
        despojar(q);
        LVGL.objSetPos(q, x, y);
        LVGL.objSetSize(q, 118, 26);
        LVGL.setRadius(q, 10, LVGL.PART_MAIN);
        LVGL.setBgColor(q, 0x1b2a42, LVGL.PART_MAIN);
        LVGL.setPadAll(q, 5, LVGL.PART_MAIN);
        lbl(q, 0, 1, nombre, LVGL.FONT_UNSCII_8, C_MUTED);
        lbl(q, 0, 12, valor, LVGL.FONT_MONTSERRAT_14, color);
    }

    static void crearDrawer(int parent) {
        overlay = LVGL.objCreate(parent);
        despojar(overlay);
        LVGL.objSetPos(overlay, 0, 34);
        LVGL.objSetSize(overlay, 320, 446);
        LVGL.setBgColor(overlay, 0x02060e, LVGL.PART_MAIN);
        LVGL.setBgOpa(overlay, 160, LVGL.PART_MAIN);
        LVGL.objAddFlag(overlay, LVGL.FLAG_HIDDEN);

        drawer = LVGL.objCreate(parent);
        despojar(drawer);
        LVGL.objSetPos(drawer, 0, 34);
        LVGL.objSetSize(drawer, 272, 446);
        LVGL.setBgColor(drawer, 0x132033, LVGL.PART_MAIN);
        LVGL.setBgOpa(drawer, 255, LVGL.PART_MAIN);
        LVGL.setPadAll(drawer, 10, LVGL.PART_MAIN);
        LVGL.objAddFlag(drawer, LVGL.FLAG_HIDDEN);

        lbl(drawer, 0, 0, "Panel de widgets", LVGL.FONT_MONTSERRAT_14, C_TEXT);
        int cerrar = LVGL.btnCreate(drawer);
        despojar(cerrar);
        LVGL.objSetPos(cerrar, 192, -4);
        LVGL.objSetSize(cerrar, 60, 22);
        LVGL.setRadius(cerrar, 999, LVGL.PART_MAIN);
        LVGL.setBgColor(cerrar, 0x20304a, LVGL.PART_MAIN);
        int ct = lbl(cerrar, 0, 0, "Cerrar", LVGL.FONT_UNSCII_8, C_MUTED);
        LVGL.objSetAlign(ct, LVGL.ALIGN_CENTER);

        int wifi = widget(drawer, 0, 30, 118, 80, "Wi-Fi");
        wifiState = lbl(wifi, 0, 20, "Sin enlace", LVGL.FONT_MONTSERRAT_14, C_TEXT);
        wifiIpLbl = lbl(wifi, 0, 40, "IP: sin red", LVGL.FONT_UNSCII_8, C_MUTED);
        for (int i = 0; i < 4; i++) {
            wifiBars[i] = LVGL.objCreate(wifi);
            despojar(wifiBars[i]);
            LVGL.objSetSize(wifiBars[i], 3, 4 + i * 3);
            LVGL.objSetPos(wifiBars[i], i * 5, 62 - (4 + i * 3));
            LVGL.setBgColor(wifiBars[i], 0x384559, LVGL.PART_MAIN);
        }

        int bateria = widget(drawer, 134, 30, 118, 80, "Bateria");
        bateriaDrawerLbl = lbl(bateria, 0, 20, "0%", LVGL.FONT_MONTSERRAT_14, C_TEXT);
        lbl(bateria, 0, 40, "2 h 35 min restantes", LVGL.FONT_UNSCII_8, C_MUTED);
        bateriaBarFill = barra(bateria, 0, 62, 102, C_ACCENT);

        int now = widget(drawer, 0, 116, 252, 60, "");
        int caratula = LVGL.objCreate(now);
        despojar(caratula);
        LVGL.objSetSize(caratula, 42, 42);
        LVGL.setBgColor(caratula, 0x60a5fa, LVGL.PART_MAIN);
        lbl(caratula, 0, 0, "\uF001", LVGL.FONT_MONTSERRAT_18, 0xffffff);
        lbl(now, 50, 4, "Lofi Focus Mix", LVGL.FONT_MONTSERRAT_14, C_TEXT);
        lbl(now, 50, 24, "Reproductor - 01:23 / 03:02", LVGL.FONT_UNSCII_8, C_MUTED);
        barra(now, 50, 44, 190, C_ACCENT2);

        int rapidos = widget(drawer, 0, 182, 252, 120, "Accesos rapidos");
        lbl(rapidos, 186, 0, "Controles", LVGL.FONT_UNSCII_8, C_MUTED);
        quick(rapidos, 0, 24,  "Brillo",       "70 %",     C_TEXT);
        quick(rapidos, 134, 24, "Volumen",      "45 %",     C_TEXT);
        quick(rapidos, 0, 56,  "Bluetooth",    "Activo",   C_ACCENT2);
        quick(rapidos, 134, 56, "Modo avion",   "Apagado",  C_MUTED);
        quick(rapidos, 0, 88,  "Linterna",     "Apagada",  C_MUTED);
        quick(rapidos, 134, 88, "Hotspot",      "Apagado",  C_MUTED);

        int disp = widget(drawer, 0, 308, 252, 108, "Dispositivo");
        lbl(disp, 186, 0, "ST7796", LVGL.FONT_UNSCII_8, C_MUTED);
        quick(disp, 0, 24,  "Pantalla",   "320x480",      C_TEXT);
        quick(disp, 134, 24, "Orientacion", "Vertical",   C_TEXT);
        quick(disp, 0, 56,  "RAM",        "38 %",         C_ACCENT2);
        quick(disp, 134, 56, "Almacen",   "12.4 GB libres", C_TEXT);

        tirador = LVGL.btnCreate(parent);
        despojar(tirador);
        LVGL.objSetPos(tirador, 0, 60);
        LVGL.objSetSize(tirador, 18, 90);
        LVGL.setRadius(tirador, 8, LVGL.PART_MAIN);
        LVGL.setBgColor(tirador, 0x20304a, LVGL.PART_MAIN);
        lbl(tirador, 0, 0, "W\nI\nD\nG\nE\nT\nS", LVGL.FONT_UNSCII_8, C_TEXT);
    }

    /* ---------------- footer ----------------------------------------- */

    static void crearFooter(int parent) {
        int f = LVGL.objCreate(parent);
        despojar(f);
        LVGL.objSetPos(f, 0, 450);
        LVGL.objSetSize(f, 320, 30);
        LVGL.setBgColor(f, 0x0a101c, LVGL.PART_MAIN);
        for (int i = 0; i < N_PAGINAS; i++) {
            dotHalos[i] = LVGL.objCreate(f);
            despojar(dotHalos[i]);
            LVGL.objSetSize(dotHalos[i], 26, 18);
            LVGL.setRadius(dotHalos[i], 999, LVGL.PART_MAIN);
            LVGL.setBgColor(dotHalos[i], C_ACCENT, LVGL.PART_MAIN);
            LVGL.setBgOpa(dotHalos[i], i == 0 ? 70 : 0, LVGL.PART_MAIN);
            dots[i] = LVGL.btnCreate(dotHalos[i]);
            despojar(dots[i]);
            LVGL.objSetSize(dots[i], i == 0 ? 22 : 8, i == 0 ? 8 : 8);
            LVGL.setRadius(dots[i], 999, LVGL.PART_MAIN);
            LVGL.setBgColor(dots[i], i == 0 ? C_ACCENT : 0x384559, LVGL.PART_MAIN);
            LVGL.objSetAlign(dots[i], LVGL.ALIGN_CENTER);
        }
    }

    /* ---------------- datos ------------------------------------------- */

    static void pintarWifi() {
        boolean up = Net.isConnected() == 1;
        String ip = Net.ip();
        if (up && ip != null && ip.length() > 0 && ip.indexOf("0.0.0.0") != 0) {
            LVGL.labelSetText(wifiPillLbl, "\uF1EB OK");
            LVGL.labelSetText(wifiState, "Conectado");
            LVGL.labelSetText(wifiIpLbl, "IP: " + ip);
            for (int i = 0; i < 4; i++)
                LVGL.setBgColor(wifiBars[i], wifiQ >= (i + 1) * 25
                                ? C_ACCENT2 : 0x384559, LVGL.PART_MAIN);
        } else if (up) {
            LVGL.labelSetText(wifiPillLbl, "\uF1EB dhcp");
            LVGL.labelSetText(wifiState, "Asociado");
            LVGL.labelSetText(wifiIpLbl, "IP: dhcp...");
            for (int i = 0; i < 4; i++)
                LVGL.setBgColor(wifiBars[i], 0x384559, LVGL.PART_MAIN);
        } else {
            LVGL.labelSetText(wifiPillLbl, "\uF1EB --");
            LVGL.labelSetText(wifiState, "Sin enlace");
            LVGL.labelSetText(wifiIpLbl, "IP: sin red");
            for (int i = 0; i < 4; i++)
                LVGL.setBgColor(wifiBars[i], 0x384559, LVGL.PART_MAIN);
        }
    }

    static void pintarBateria() {
        int pct = Power.percent();
        String simbolo;
        if (pct >= 95) simbolo = "\uF100";
        else if (pct >= 70) simbolo = "\uF102";
        else if (pct >= 45) simbolo = "\uF103";
        else if (pct >= 20) simbolo = "\uF104";
        else simbolo = "\uF101";
        LVGL.labelSetText(bateriaPillLbl, simbolo + " " + pct + "%");
        LVGL.labelSetText(bateriaDrawerLbl, pct + "%");
        LVGL.objSetWidth(bateriaBarFill, 102 * pct / 100);
    }

    static void pintarReloj() {
        String t = Sys.timeText();
        if (t == null || t.length() < 5) t = "--:-- --";
        LVGL.labelSetText(bannerHora, t);
        LVGL.labelSetText(bannerFecha, Sys.dateText());
        LVGL.labelSetText(bannerUptime, Sys.uptimeText());
    }

    /* ---------------- páginas y eventos ------------------------------- */

    static void mostrarPagina(int n) {
        if (n < 0) n = 0;
        if (n >= N_PAGINAS) n = N_PAGINAS - 1;
        for (int i = 0; i < N_PAGINAS; i++) {
            if (i == n) LVGL.objClearFlag(pages[i], LVGL.FLAG_HIDDEN);
            else LVGL.objAddFlag(pages[i], LVGL.FLAG_HIDDEN);
            LVGL.setBgOpa(dotHalos[i], i == n ? 70 : 0, LVGL.PART_MAIN);
            LVGL.objSetSize(dots[i], i == n ? 22 : 8, 8);
            LVGL.setRadius(dots[i], i == n ? 999 : 8, LVGL.PART_MAIN);
            LVGL.setBgColor(dots[i], i == n ? C_ACCENT : 0x384559, LVGL.PART_MAIN);
        }
        paginaActual = n;
    }

    static void toggleDrawer(boolean abrir) {
        if (abrir) {
            LVGL.objClearFlag(overlay, LVGL.FLAG_HIDDEN);
            LVGL.objClearFlag(drawer, LVGL.FLAG_HIDDEN);
        } else {
            LVGL.objAddFlag(overlay, LVGL.FLAG_HIDDEN);
            LVGL.objAddFlag(drawer, LVGL.FLAG_HIDDEN);
        }
    }

    static void cerrarApp() {
        if (appActual < 0) return;
        Sys.invoke(appIds[appActual], "destroy", 0);
        LVGL.objDel(appRoot);
        appRoot = 0;
        appActual = -1;
        LVGL.scrLoad(scr);
        IO.println("ui-java: volviendo al dashboard");
    }

    static void abrirApp(int idx) {
        if (idx < 0 || idx >= NAPPS) return;

        if (appIds[idx] == 0) {
            String ruta = "/java/apps/" + CLASES[idx] + ".class";
            appIds[idx] = Sys.loadClass(ruta);
            if (appIds[idx] == 0) {
                IO.println("ui-java: no cargo " + CLASES[idx]);
                return;
            }
        }

        if (appActual >= 0) {
            Sys.invoke(appIds[appActual], "destroy", 0);
            LVGL.objDel(appRoot);
        }

        appRoot = LVGL.objCreate(0);
        LVGL.objSetSize(appRoot, 320, 480);
        LVGL.setBgColor(appRoot, C_BG2, LVGL.PART_MAIN);
        Sys.invoke(appIds[idx], "init", appRoot);
        LVGL.scrLoad(appRoot);
        appActual = idx;
        IO.println("ui-java: abriendo '" + NOMBRES[idx] + "'");
    }

    static void eventos() {
        while (LVGL.pollEvent() == 1) {
            int code = LVGL.eventCode();
            int w = LVGL.eventWidget();
            int x = LVGL.eventPointX();
            int y = LVGL.eventPointY();

            if (code == LVGL.EVENT_PRESSED) {
                tocando = true; x0 = x; y0 = y; x1 = x; y1 = y;
            } else if (code == LVGL.EVENT_PRESSING && tocando) {
                x1 = x; y1 = y;
            } else if (code == LVGL.EVENT_RELEASED) {
                int dx = x1 - x0;
                int dy = y0 - y1;
                int adx = dx < 0 ? -dx : dx;
                int ady = dy < 0 ? -dy : dy;

                if (appActual >= 0 && y0 >= 400 && dy > 60 && dy > adx) {
                    cerrarApp();
                } else if (appActual < 0 && adx >= 50 && adx > ady) {
                    mostrarPagina(paginaActual + (dx > 0 ? -1 : 1));
                }
                tocando = false;
            } else if (code == LVGL.EVENT_CLICKED) {
                if (appActual >= 0) {
                    Sys.invoke(appIds[appActual], "tick", w);
                    LVGL.eventPop();
                    continue;
                }
                if (w == tirador || w == overlay) {
                    toggleDrawer(w == tirador);
                } else {
                    for (int i = 0; i < NAPPS; i++)
                        if (w == appBtns[i]) { abrirApp(i); break; }
                    for (int i = 0; i < N_PAGINAS; i++)
                        if (w == dots[i]) { mostrarPagina(i); break; }
                }
            }
            LVGL.eventPop();
        }
    }

    /* ---------------- entrada ----------------------------------------- */

    public static void main(String[] args) {
        IO.println("UiDashboard Java: arrancando");

        scr = LVGL.screen();
        despojar(scr);
        LVGL.objSetSize(scr, 320, 480);
        LVGL.setBgColor(scr, C_BG2, LVGL.PART_MAIN);
        brillo(scr, -70, -90, 0x1c3158);
        brillo(scr, 210, 320, 0x12324d);

        crearStatusbar(scr);
        for (int i = 0; i < N_PAGINAS; i++) crearPagina(scr, i);
        crearDrawer(scr);
        crearFooter(scr);
        mostrarPagina(0);

        LVGL.scrLoad(scr);
        Sys.startTimeSync();
        IO.println("ui-java: dashboard listo (" + N_PAGINAS + " paginas x 11 apps)");

        pintarWifi();
        pintarBateria();
        pintarReloj();
        ultimoWifi = HW.millis();
        ultimoBateria = HW.millis();
        ultimoReloj = HW.millis();
        ultimoRssi = HW.millis() - 15000;

        for (;;) {
            eventos();
            int now = HW.millis();

            if (now - ultimoRssi >= 15000) {
                wifiQ = Net.signalQuality();
                ultimoRssi = now;
            }
            if (now - ultimoWifi >= 1000) { pintarWifi(); ultimoWifi = now; }
            if (now - ultimoBateria >= 5000) { pintarBateria(); ultimoBateria = now; }
            if (now - ultimoReloj >= 1000) { pintarReloj(); ultimoReloj = now; }
            if (appActual >= 0) Sys.invoke(appIds[appActual], "tick", 0);
            Sys.sleep(20);
        }
    }
}
