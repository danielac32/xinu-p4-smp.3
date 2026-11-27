package esp32p4;

/**
 * esp32p4.Sys — servicios del kernel desde Java.
 *
 * Permite a una app lanzar otra .class como tarea, matarla, dormir o ceder la
 * CPU y consultar su tid.  Se apoya en que la VM es reentrante: cada tarea
 * java tiene su propia instancia del interprete.  El cuerpo C esta en
 * device/jvm/native_sys.c.
 *
 * runHere() es lo que usa el workspace para abrir una app sin perder su
 * propio estado: guarda el interprete de quien llama, ejecuta la otra clase
 * hasta que retorna, y lo restaura.
 */
public class Sys {

    /**
     * Lanza /java/&lt;cls&gt;.class como tarea, con {@code args} en su
     * main(String[]), y espera a que termine.  Devuelve 1 si ok.
     */
    public static native int run(String cls, String[] args);

    /**
     * Ejecuta /java/&lt;cls&gt;.class en la tarea ACTUAL (sin crear tarea
     * nueva): el estado JVM se guarda y se restaura, asi que el llamador
     * reanuda intacto.  Bloqueante.  Devuelve 1 si ok.
     */
    public static native int runHere(String cls, String[] args);

    /**
     * Carga un {@code .class} como applet en la MISMA instancia de JVM donde
     * corre quien llama.  No crea tarea, no ejecuta {@code main()} y no
     * borra el estado del llamador.  Devuelve un id &gt; 0, o 0 si falla.
     */
    public static native int loadClass(String path);

    /**
     * Invoca un metodo estatico {@code nombre(int)} de la applet {@code id}.
     * Devuelve el entero que devuelva el metodo, o 0 si no existe.
     */
    public static native int invoke(int id, String nombre, int arg);

    /** Arranca la sincronizacion de hora por red (no bloquea). */
    public static native void startTimeSync();

    /** Hora actual "HH:MM AM/PM" (o "--:-- --" si aun no hay red). */
    public static native String timeText();

    /** Fecha actual "Dom 25 Nov" (o "-- ---"). */
    public static native String dateText();

    /** Uptime del kernel "H:MM:SS" o "Nd HH:MM". */
    public static native String uptimeText();

    /** Descarga la applet {@code id} y libera sus estructuras del parser. */
    public static native int unloadClass(int id);

    /** Mata la tarea {@code tid}.  Devuelve 1 si ok. */
    public static native int kill(int tid);

    /**
     * Lanza /java/&lt;cls&gt;.class como tarea y devuelve su tid.  Es el modelo
     * ANTIGUO (una JVM por app); se conserva por compatibilidad, pero el
     * dashboard nuevo usa loadClass()/invoke() dentro de una sola JVM.
     */
    public static native int start(String cls);

    /** Manda {@code value} (&gt;0) a la tarea {@code tid}.  Devuelve 1 si ok. */
    public static native int send(int tid, int value);

    /** Saca el mensaje pendiente de esta tarea, o -1 si no hay ninguno. */
    public static native int recv();

    /** 1 si la tarea {@code tid} sigue existiendo. */
    public static native int alive(int tid);

    /**
     * Tid de la hebra que lanzo esta.  Como el launcher crea cada app desde su
     * propia hebra, el padre de una app es el workspace: por ahi puede pedirle
     * que la pase a segundo plano sin que el kernel lleve la cuenta de quien
     * manda.
     */
    public static native int parent();

    /** Pico de pila observado por esta tarea, en bytes. */
    public static native int stackPeak();

    /** Tamano de la pila de esta tarea, en bytes. */
    public static native int stackTotal();

    /* Codigos de mensaje entre el workspace y una app (Sys.send/recv).
     * Un launcher y una app son dos tareas distintas y se hablan por el canal
     * de mensajes de Xinu.  Xinu admite UN mensaje sin leer por hebra, asi que
     * el que manda tiene que reintentar o aceptar el rechazo. */
    public static final int MSG_SHOW = 1;   /**< vuelve al frente             */
    public static final int MSG_QUIT = 2;   /**< cierra y libera la UI        */
    public static final int MSG_HIDE = 3;   /**< la app pide pasar a atras    */
    public static final int MSG_FREE = 4;   /**< suelta sus widgets, sigue viva */

    /* Estos codigos son del modelo antiguo de tareas Java.  El dashboard con
     * applets no los usa: cada applet se descarga con unloadClass() y el
     * unico dueno de la pantalla es dashboard.class. */

    /** Duerme la tarea actual {@code ms} ms (cede la CPU). */
    public static native int sleep(int ms);

    /** Cede la CPU.  Devuelve 1. */
    public static native int yield();

    /** Tid de la tarea actual. */
    public static native int tid();
}
