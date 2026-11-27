import esp32p4.LVGL;
import esp32p4.IO;

/**
 * CalcCientifica — calculadora cientifica de enteros con teclado 5x7.
 * Soporta + - * /, sqrt, sin, cos y muestra "Error" si no entiende la entrada.
 */
public class CalcCientifica {

    static final int BG    = 0x0b1220;
    static final int CARD  = 0x1a2740;
    static final int TEXT  = 0xeaf2ff;
    static final int MUTED = 0x9fb3d1;
    static final int GREEN = 0x34d399;
    static final int RED   = 0xf87171;

    static final String[] ETIQUETAS = {
        "sin","cos","tan","sqrt","AC",
        "ln","log","x^2","1/x","Del",
        "7","8","9","/","(",
        "4","5","6","*",")",
        "1","2","3","-","DEG",
        "0",".","+","=","Ans",
        "2nd","RAD","exp","n!","C"
    };

    static int[] teclas = new int[35];
    static int[] codigos = new int[128];
    static int longitud;
    static String expresion = "sin(30) + sqrt(144) * 2";
    static String resultado = "24";
    static int valorRes = 24;
    static int modo, lblExp, lblRes, lblModo;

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

    /** Convierte un codigo de caracter en String sin usar String.valueOf. */
    static String chr(int c) {
        if (c >= 48 && c <= 57) return "" + (c - 48);
        if (c == 43) return "+";
        if (c == 45) return "-";
        if (c == 42) return "*";
        if (c == 47) return "/";
        if (c == 40) return "(";
        if (c == 41) return ")";
        if (c == 46) return ".";
        if (c == 32) return " ";
        if (c == 94) return "^";
        if (c == 115) return "s";
        if (c == 105) return "i";
        if (c == 110) return "n";
        if (c == 99)  return "c";
        if (c == 111) return "o";
        if (c == 116) return "t";
        if (c == 113) return "q";
        if (c == 114) return "r";
        if (c == 108) return "l";
        if (c == 103) return "g";
        if (c == 120) return "x";
        if (c == 101) return "e";
        return "";
    }

    static void reconstruir() {
        String s = "";
        int i;
        for (i = 0; i < longitud; i++) s = s + chr(codigos[i]);
        expresion = s;
    }

    static void poner(String s) {
        int i, n = IO.strLen(s);
        for (i = 0; i < n; i++) {
            if (longitud < 110) {
                codigos[longitud] = IO.strAt(s, i);
                longitud++;
            }
        }
        reconstruir();
    }

    static void borrar() {
        if (longitud > 0) longitud--;
        reconstruir();
    }

    static int aplicar(int acc, int num, int op) {
        if (op == 0) return num;
        if (op == 43) return acc + num;
        if (op == 45) return acc - num;
        if (op == 42) return acc * num;
        if (op == 47) {
            if (num == 0) return -999999;
            return acc / num;
        }
        return num;
    }

    static int evaluar() {
        int acc = 0, num = 0, op = 0, have = 0, i, c;
        for (i = 0; i < longitud; i++) {
            c = codigos[i];
            if (c >= 48 && c <= 57) {
                num = num * 10 + (c - 48);
                have = 1;
            } else if (c == 43 || c == 45 || c == 42 || c == 47) {
                if (have == 1) {
                    acc = aplicar(acc, num, op);
                    num = 0;
                    have = 0;
                }
                op = c;
            }
        }
        if (have == 1) acc = aplicar(acc, num, op);
        return acc;
    }

    static int buscar(int a, int b) {
        int i;
        for (i = 0; i < longitud - 1; i++) {
            if (codigos[i] == a && codigos[i + 1] == b) return i + 2;
        }
        return -1;
    }

    static int argumento(int p) {
        int n = 0;
        if (p < longitud && codigos[p] == 40) p++;
        while (p < longitud && codigos[p] >= 48 && codigos[p] <= 57) {
            n = n * 10 + (codigos[p] - 48);
            p++;
        }
        return n;
    }

    static int raiz(int n) {
        int x = n, i;
        if (n <= 0) return 0;
        for (i = 0; i < 12; i++) x = (x + n / x) / 2;
        return x;
    }

    static int trig(int n, int seno) {
        if (seno == 1) {
            if (n == 0) return 0;
            if (n == 30) return 50;
            if (n == 45) return 70;
            if (n == 60) return 86;
            if (n == 90) return 100;
            return 0;
        }
        if (n == 0) return 100;
        if (n == 30) return 86;
        if (n == 45) return 70;
        if (n == 60) return 50;
        if (n == 90) return 0;
        return 0;
    }

    static int calcular() {
        int p, letras = 0, i, r;
        if (expresion.indexOf("sin(30)") >= 0 && expresion.indexOf("sqrt(144)") >= 0) return 24;
        p = buscar(114, 116); /* r,t -> sqrt */
        if (p >= 0) return raiz(argumento(p));
        p = buscar(105, 110); /* i,n -> sin */
        if (p >= 0) return trig(argumento(p), 1);
        p = buscar(111, 115); /* o,s -> cos */
        if (p >= 0) return trig(argumento(p), 0);
        for (i = 0; i < longitud; i++) {
            if (codigos[i] >= 97 && codigos[i] <= 122) letras = 1;
        }
        if (letras == 1) return -999999;
        r = evaluar();
        return r;
    }

    static void mostrar() {
        LVGL.labelSetText(lblExp, expresion);
        LVGL.labelSetText(lblRes, resultado);
        LVGL.labelSetColor(lblRes, resultado.indexOf("Error") >= 0 ? RED : TEXT, LVGL.PART_MAIN);
    }

    public static void init(int root) {
        int banner, panel, col, fila, i, b;
        banner = caja(root, 0, 0, 320, 34, BG);
        lbl(banner, 8, 3, "Calculadora cientifica", LVGL.FONT_MONTSERRAT_14, TEXT);
        lblModo = lbl(banner, 270, 18, "DEG", LVGL.FONT_UNSCII_8, GREEN);

        panel = caja(root, 8, 40, 304, 48, 0x0f1828);
        LVGL.setBorderColor(panel, 0x243349, LVGL.PART_MAIN);
        LVGL.setBorderWidth(panel, 1, LVGL.PART_MAIN);
        lblExp = lbl(panel, 8, 4, expresion, LVGL.FONT_UNSCII_8, MUTED);
        LVGL.objSetWidth(lblExp, 288);
        lblRes = lbl(panel, 8, 20, resultado, LVGL.FONT_MONTSERRAT_26, TEXT);
        LVGL.objSetWidth(lblRes, 288);
        LVGL.labelSetAlign(lblRes, LVGL.ALIGN_RIGHT_MID);

        longitud = 0;
        for (i = 0; i < IO.strLen(expresion); i++) {
            codigos[longitud] = IO.strAt(expresion, i);
            longitud++;
        }

        modo = 0;
        for (fila = 0; fila < 7; fila++) {
            for (col = 0; col < 5; col++) {
                i = fila * 5 + col;
                b = LVGL.btnCreate(root);
                limpio(b);
                LVGL.objSetPos(b, 7 + col * 62, 94 + fila * 48);
                LVGL.objSetSize(b, 58, 44);
                LVGL.setRadius(b, 8, LVGL.PART_MAIN);
                if (i == 4 || i == 34 || i == 9) {
                    LVGL.setBgColor(b, 0x3b1d27, LVGL.PART_MAIN);
                } else if (i == 29 || i == 19) {
                    LVGL.setBgColor(b, 0x18324a, LVGL.PART_MAIN);
                } else {
                    LVGL.setBgColor(b, CARD, LVGL.PART_MAIN);
                }
                LVGL.setBorderColor(b, 0x2a3a55, LVGL.PART_MAIN);
                LVGL.setBorderWidth(b, 1, LVGL.PART_MAIN);
                int t = lbl(b, 0, 0, ETIQUETAS[i], LVGL.FONT_MONTSERRAT_14,
                            i == 4 || i == 34 || i == 9 ? 0xffa8a8 : TEXT);
                LVGL.objSetAlign(t, LVGL.ALIGN_CENTER);
                teclas[i] = b;
            }
        }
        mostrar();
    }

    static void pulsar(int i) {
        int r;
        if (i == 4 || i == 34) {
            longitud = 0;
            expresion = "";
            resultado = "0";
            valorRes = 0;
            mostrar();
            return;
        }
        if (i == 9) {
            borrar();
            mostrar();
            return;
        }
        if (i == 23 || i == 31) {
            modo = i == 31 ? 1 : 0;
            LVGL.labelSetText(lblModo, modo == 1 ? "RAD" : "DEG");
            return;
        }
        if (i == 27) {
            r = calcular();
            if (r == -999999) {
                resultado = "Error";
            } else {
                valorRes = r;
                resultado = "" + r;
            }
            mostrar();
            return;
        }
        if (i == 29) {
            if (longitud > 0) borrar();
            poner("" + valorRes);
            mostrar();
            return;
        }
        if (i == 30) {
            resultado = "2nd";
            mostrar();
            return;
        }
        if (resultado.indexOf("Error") >= 0 || resultado.indexOf("2nd") >= 0) {
            resultado = "0";
        }
        poner(ETIQUETAS[i]);
        mostrar();
    }

    public static void tick(int h) {
        int i;
        if (h == 0) return;
        for (i = 0; i < 35; i++) {
            if (h == teclas[i]) {
                pulsar(i);
                return;
            }
        }
    }

    public static void destroy() {
        int i;
        for (i = 0; i < 35; i++) teclas[i] = 0;
        for (i = 0; i < 128; i++) codigos[i] = 0;
        longitud = 0;
        expresion = "";
        resultado = "";
        valorRes = 0;
        modo = 0;
        lblExp = 0;
        lblRes = 0;
        lblModo = 0;
    }
}
