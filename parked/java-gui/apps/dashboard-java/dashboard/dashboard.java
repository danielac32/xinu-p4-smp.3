import esp32p4.FAT;
import esp32p4.IO;
import esp32p4.Sys;

/**
 * dashboard.class — primer banco de pruebas del modelo "applets".
 *
 * Esta clase es la UNICA que se lanza como programa (tiene main).  Al
 * arrancar lista /java/apps, carga cada .class con Sys.loadClass() y usa
 * sus metodos con Sys.invoke() DENTRO DE LA MISMA JVM.  Las applets no
 * tienen main, no crean hebra y no roban la pantalla.
 *
 * En esta fase no se toca LVGL: solo Serial y FAT.  La intencion es validar
 * que el estado del dashboard sobrevive a varias cargas/invocaciones.
 */
public class dashboard {

    public static void main(String[] args) {
        IO.println("dashboard Java: arrancando");

        String[] files = FAT.list("/java/apps");
        int n = files.length;
        IO.println("applets encontradas=" + n);

        int[] ids = new int[n];
        int loaded = 0;

        for (int i = 0; i < n; i++) {
            String path = "/java/apps/" + files[i];
            int id = Sys.loadClass(path);
            if (id > 0) {
                ids[loaded++] = id;
                Sys.invoke(id, "run", 0);
            } else {
                IO.println("no cargue " + files[i]);
            }
        }

        IO.println("applets cargadas=" + loaded);

        /* Bucle persistente: si el dashboard se rompiera al invocar, aqui
         * se veria en seguida.  Cada 5 s pide el mismo calculo a cada applet. */
        for (;;) {
            for (int i = 0; i < loaded; i++) {
                IO.println("calc=" + Sys.invoke(ids[i], "calc", 21));
            }
            Sys.sleep(5000);
        }
    }
}
