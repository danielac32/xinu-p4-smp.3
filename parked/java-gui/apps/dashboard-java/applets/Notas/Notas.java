import esp32p4.LVGL;

/**
 * Notas.class — replica de ui/app_notas.c adaptada a la JVM.
 *
 * Banner "Notas" + contador, lista de tarjetas, pie con "+" naranja y editor
 * superpuesto con dos campos y botones Guardar/Borrar/Cerrar.  La
 * persistencia se simula con arrays de String: no se toca la FAT real.
 * Como la JVM no expone textarea, tocar un campo del editor recorre una
 * lista de textos preparada (escritura simulada).
 */
public class Notas {

    static final int C_TOP   = 0x121b2f;
    static final int C_BOT   = 0x0b1220;
    static final int C_TEXTO = 0xeaf2ff;
    static final int C_MUTED = 0x9fb3d1;
    static final int C_OCULT = 0x6b7f99;
    static final int C_CARD  = 0x141f30;
    static final int C_BD    = 0x202c3e;
    static final int C_VERDE = 0x34d399;
    static final int C_ROJO  = 0xfb7185;

    static final int MAX = 8;

    static String[] tit = new String[MAX];
    static String[] cuer = new String[MAX];
    static String[] fec = new String[MAX];
    static int[] usado = new int[MAX];
    static int total;

    static String[] titOpc = {
        "Nueva nota", "Ideas", "Recordatorio", "Proyecto", "Compras"
    };
    static String[] cuerOpc = {
        "Escribe aqui el contenido de la nota.",
        "Reunion a las 10:00 en la sala grande.",
        "Comprar leche, pan y cafe.",
        "Repasar el diseno del tablero antes del viernes.",
        "Llamar a casa por la tarde."
    };

    static int countL, list, masBtn;
    static int editor, edEstado, titCampo, cuerCampo, titL, cuerL;
    static int bGuardar, bBorrar, bCerrar;
    static int editIdx, edAbierto, titOpcIdx, cuerOpcIdx;
    static String edTit, edCuer;

    /* Burbujeo: duplicamos eventos; registro el subarbol y deduplico. */
    static int[] clickH = new int[80];
    static int[] clickC = new int[80];
    static int nClick, nFijos, ultimo;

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
        if (w != 0) LVGL.objSetWidth(o, w);
        return o;
    }

    static int boton(int p, int x, int y, int w, int h, String s, int c,
                     int fuente, int code, int textoOscuro) {
        int b = caja(p, x, y, w, h, c);
        LVGL.setRadius(b, 8, LVGL.PART_MAIN);
        int t = lbl(b, 0, 8, s, fuente,
                    textoOscuro == 1 ? 0x1f2937 : C_TEXTO, w);
        LVGL.objSetAlign(t, LVGL.ALIGN_CENTER);
        reg(b, code);
        reg(t, code);
        return b;
    }

    /* ---------------- modelo ----------------------------------------- */

    static void actualizar() {
        int i;
        LVGL.labelSetText(countL, total + " notas");
        nClick = nFijos;   /* se reponen solo las filas de la lista */
        LVGL.objClean(list);
        for (i = 0; i < MAX; i++) {
            if (usado[i] == 0) continue;
            int y = i * 58;   /* una tarjeta por hueco */
            int row = caja(list, 0, y, 296, 52, C_CARD);
            LVGL.setRadius(row, 10, LVGL.PART_MAIN);
            LVGL.setBorderColor(row, C_BD, LVGL.PART_MAIN);
            LVGL.setBorderWidth(row, 1, LVGL.PART_MAIN);
            int t = lbl(row, 8, 4, tit[i], LVGL.FONT_MONTSERRAT_14, C_TEXTO, 0);
            int c = lbl(row, 8, 22, cuer[i], LVGL.FONT_UNSCII_8, C_MUTED, 270);
            LVGL.labelSetLongMode(c, LVGL.LABEL_LONG_DOT);
            int f = lbl(row, 8, 38, fec[i], LVGL.FONT_UNSCII_8, C_OCULT, 0);
            reg(row, 10 + i);
            reg(t, 10 + i);
            reg(c, 10 + i);
            reg(f, 10 + i);
        }
    }

    static void abrir(int i, int nuevo) {
        editIdx = i;
        edAbierto = 1;
        LVGL.objClearFlag(editor, LVGL.FLAG_HIDDEN);
        if (nuevo == 0) {
            LVGL.labelSetText(edEstado, "Editar nota");
            edTit = tit[i];
            edCuer = cuer[i];
        } else {
            LVGL.labelSetText(edEstado, "Nueva nota");
            edTit = titOpc[0];
            edCuer = cuerOpc[0];
            titOpcIdx = 0;
            cuerOpcIdx = 0;
        }
        LVGL.labelSetText(titL, edTit);
        LVGL.labelSetText(cuerL, edCuer);
    }

    static void nueva() {
        int i;
        for (i = 0; i < MAX; i++) {
            if (usado[i] == 0) break;
        }
        if (i >= MAX) return;
        abrir(i, 1);
    }

    static void guardar() {
        if (editIdx < 0 || editIdx >= MAX) return;
        if (usado[editIdx] == 0) {
            usado[editIdx] = 1;
            fec[editIdx] = "Hoy";
            total++;
        }
        tit[editIdx] = edTit;
        cuer[editIdx] = edCuer;
        edAbierto = 0;
        LVGL.objAddFlag(editor, LVGL.FLAG_HIDDEN);
        actualizar();
    }

    static void borrar() {
        if (editIdx >= 0 && editIdx < MAX && usado[editIdx] == 1) {
            usado[editIdx] = 0;
            total--;
        }
        edAbierto = 0;
        LVGL.objAddFlag(editor, LVGL.FLAG_HIDDEN);
        actualizar();
    }

    static void cerrar() {
        edAbierto = 0;
        LVGL.objAddFlag(editor, LVGL.FLAG_HIDDEN);
    }

    static void cicloTitulo() {
        titOpcIdx++;
        if (titOpcIdx >= titOpc.length) titOpcIdx = 0;
        edTit = titOpc[titOpcIdx];
        LVGL.labelSetText(titL, edTit);
    }

    static void cicloCuerpo() {
        cuerOpcIdx++;
        if (cuerOpcIdx >= cuerOpc.length) cuerOpcIdx = 0;
        edCuer = cuerOpc[cuerOpcIdx];
        LVGL.labelSetText(cuerL, edCuer);
    }

    /* ---------------- contrato --------------------------------------- */

    public static void init(int root) {
        int i;
        nClick = 0;
        ultimo = -1;
        total = 0;
        editIdx = -1;
        edAbierto = 0;
        titOpcIdx = 0;
        cuerOpcIdx = 0;
        edTit = titOpc[0];
        edCuer = cuerOpc[0];
        for (i = 0; i < MAX; i++) {
            tit[i] = "";
            cuer[i] = "";
            fec[i] = "";
            usado[i] = 0;
        }

        /* dos notas de ejemplo para que la lista no arranque vacia */
        tit[0] = "Ideas";            cuer[0] = "Reunion a las 10:00 en la sala grande.";
        fec[0] = "Hoy - 09:12";      usado[0] = 1;  total++;
        tit[1] = "Recordatorio";     cuer[1] = "Comprar leche, pan y cafe.";
        fec[1] = "Ayer - 18:40";     usado[1] = 1;  total++;

        int bar = caja(root, 0, 0, 320, 34, C_TOP);
        LVGL.setBorderColor(bar, 0x202b3a, LVGL.PART_MAIN);
        LVGL.setBorderWidth(bar, 1, LVGL.PART_MAIN);
        lbl(root, 10, 9, "Notas", LVGL.FONT_MONTSERRAT_14, C_TEXTO, 0);
        countL = lbl(root, 226, 12, "0 notas", LVGL.FONT_UNSCII_8, C_MUTED, 0);

        list = LVGL.objCreate(root);
        limpio(list);
        LVGL.objSetPos(list, 10, 44);
        LVGL.objSetSize(list, 300, 380);
        LVGL.setBgOpa(list, 0, LVGL.PART_MAIN);

        caja(root, 0, 438, 320, 1, 0x202b3a);
        lbl(root, 14, 450, "Notas", LVGL.FONT_UNSCII_8, C_MUTED, 0);
        masBtn = caja(root, 252, 442, 42, 42, 0xf59e0b);
        LVGL.setRadius(masBtn, 999, LVGL.PART_MAIN);
        int masL = lbl(masBtn, 0, 8, "+", LVGL.FONT_MONTSERRAT_26, 0x1f2937, 42);
        LVGL.objSetAlign(masL, LVGL.ALIGN_CENTER);
        reg(masBtn, 1);
        reg(masL, 1);

        /* editor oculto */
        editor = caja(root, 0, 34, 320, 446, C_BOT);
        LVGL.setBorderColor(editor, 0x2a3b55, LVGL.PART_MAIN);
        LVGL.setBorderWidth(editor, 2, LVGL.PART_MAIN);
        edEstado = lbl(editor, 12, 10, "Nueva nota", LVGL.FONT_MONTSERRAT_14,
                       C_TEXTO, 0);

        titCampo = caja(editor, 10, 36, 300, 34, 0x162136);
        LVGL.setRadius(titCampo, 10, LVGL.PART_MAIN);
        LVGL.setBorderColor(titCampo, C_BD, LVGL.PART_MAIN);
        LVGL.setBorderWidth(titCampo, 1, LVGL.PART_MAIN);
        titL = lbl(titCampo, 8, 8, edTit, LVGL.FONT_MONTSERRAT_14, C_TEXTO, 0);
        reg(titCampo, 2);
        reg(titL, 2);

        cuerCampo = caja(editor, 10, 78, 300, 104, 0x162136);
        LVGL.setRadius(cuerCampo, 10, LVGL.PART_MAIN);
        LVGL.setBorderColor(cuerCampo, C_BD, LVGL.PART_MAIN);
        LVGL.setBorderWidth(cuerCampo, 1, LVGL.PART_MAIN);
        cuerL = lbl(cuerCampo, 8, 8, edCuer, LVGL.FONT_UNSCII_8, C_TEXTO, 284);
        reg(cuerCampo, 3);
        reg(cuerL, 3);

        bGuardar = boton(editor, 12, 190, 92, 30, "Guardar", C_VERDE,
                         LVGL.FONT_UNSCII_8, 4, 1);
        bBorrar = boton(editor, 114, 190, 92, 30, "Borrar", C_ROJO,
                        LVGL.FONT_UNSCII_8, 5, 1);
        bCerrar = boton(editor, 216, 190, 92, 30, "Cerrar", 0x35404f,
                        LVGL.FONT_UNSCII_8, 6, 0);

        /* barra de escritura simulada, decorativa */
        lbl(editor, 12, 234, "Toca un campo para cambiar el texto",
            LVGL.FONT_UNSCII_8, C_OCULT, 0);

        LVGL.objAddFlag(editor, LVGL.FLAG_HIDDEN);
        nFijos = nClick;
        actualizar();
    }

    public static void tick(int h) {
        if (h == 0) { ultimo = -1; return; }
        int code = codigo(h);
        if (code < 0 || code == ultimo) return;
        ultimo = code;
        if (code == 1) { nueva(); return; }
        if (code == 2) { cicloTitulo(); return; }
        if (code == 3) { cicloCuerpo(); return; }
        if (code == 4) { guardar(); return; }
        if (code == 5) { borrar(); return; }
        if (code == 6) { cerrar(); return; }
        if (code >= 10 && code - 10 < MAX && edAbierto == 0
                && usado[code - 10] == 1)
            abrir(code - 10, 0);
    }

    public static void destroy() {
        nClick = 0;
        nFijos = 0;
        ultimo = -1;
        countL = 0;
        list = 0;
        masBtn = 0;
        editor = 0;
        edEstado = 0;
        titCampo = 0;
        cuerCampo = 0;
        titL = 0;
        cuerL = 0;
        bGuardar = 0;
        bBorrar = 0;
        bCerrar = 0;
        editIdx = -1;
        edAbierto = 0;
        total = 0;
        for (int i = 0; i < MAX; i++) usado[i] = 0;
    }
}
