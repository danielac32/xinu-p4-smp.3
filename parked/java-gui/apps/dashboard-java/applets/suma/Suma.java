import esp32p4.IO;

/**
 * Suma.class — applet de prueba para dashboard.class.
 *
 * No tiene main(): el dashboard la carga con Sys.loadClass() y llama a sus
 * metodos estaticos con Sys.invoke().  Solo usa Serial, sin LVGL.
 */
public class Suma {

    public static void run() {
        IO.println("applet Suma cargada");
    }

    public static int calc(int a) {
        return a * 2;
    }
}
