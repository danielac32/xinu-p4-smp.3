import esp32p4.IO;
import esp32p4.LVGL;
import esp32p4.Sys;

public class TestApps {
    static final String[] NOMBRES = {
        "App2048", "Breakout", "CalcCientifica", "CalcGraficadora",
        "Camara", "Chess", "Clima", "FlappyBird", "GestorArchivos",
        "GrabadoraVoz", "Notas", "Photos", "Pong", "ReproductorMusica",
        "Seguridad", "Settings", "SistemaSolar", "Snake", "Supernova",
        "SystemMonitor", "Tetris", "Tictactoe", "TasasCambio", "WifiRedes"
    };

    public static void main(String[] args) {
        int ok = 0;
        for (int i = 0; i < NOMBRES.length; i++) {
            IO.println("probando " + NOMBRES[i]);
            String ruta = "/java/apps/" + NOMBRES[i] + ".class";
            int id = Sys.loadClass(ruta);
            if (id == 0) {
                IO.println(NOMBRES[i] + " LOAD-FAIL");
                continue;
            }
            int root = LVGL.objCreate(0);
            LVGL.objSetSize(root, 320, 480);
            Sys.invoke(id, "init", root);
            Sys.invoke(id, "tick", 0);
            Sys.invoke(id, "destroy", 0);
            LVGL.objDel(root);
            IO.println(NOMBRES[i] + " OK id=" + id);
            ok++;
        }
        IO.println("test-apps: " + ok + "/" + NOMBRES.length + " OK");
    }
}
