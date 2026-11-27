package esp32p4;

/**
 * esp32p4.LVGL — construccion de UI desde Java sobre el LVGL del kernel.
 *
 * NO hay tick(): la hebra lvglui de Xinu mueve el reloj y llama a
 * lv_timer_handler().  Los natives solo crean objetos, cambian estilos y
 * consultan una cola de eventos; cada rafaga toma lvgl_lock().
 *
 * El Java maneja ENTEROS (handles), nunca punteros lv_obj_t*.  Las firma
 * reales de las funciones lv_* estan en system/exports.c; esta clase es su
 * espejo deliberado para la VM.
 */
public class LVGL {

    /* ---------------- alineacion (lv_align_t) ------------------------- */
    public static final int ALIGN_DEFAULT      = 0;
    public static final int ALIGN_TOP_LEFT     = 1;
    public static final int ALIGN_TOP_MID      = 2;
    public static final int ALIGN_TOP_RIGHT    = 3;
    public static final int ALIGN_BOTTOM_LEFT  = 4;
    public static final int ALIGN_BOTTOM_MID   = 5;
    public static final int ALIGN_BOTTOM_RIGHT = 6;
    public static final int ALIGN_LEFT_MID     = 7;
    public static final int ALIGN_RIGHT_MID    = 8;
    public static final int ALIGN_CENTER       = 9;

    /* ---------------- flags (lv_obj_flag_t) --------------------------- */
    public static final int FLAG_HIDDEN       = 1 << 0;
    public static final int FLAG_SCROLLABLE   = 1 << 4;
    public static final int FLAG_EVENT_BUBBLE = 1 << 14;

    /* ---------------- selector de estilo ------------------------------ */
    public static final int PART_MAIN = 0;

    /* ---------------- fuentes ---------------------------------------- */
    public static final int FONT_UNSCII_8      = 1;
    public static final int FONT_UNSCII_16     = 2;
    public static final int FONT_MONTSERRAT_14 = 3;
    public static final int FONT_MONTSERRAT_18 = 4;
    public static final int FONT_MONTSERRAT_26 = 5;

    /* ---------------- modos de label ---------------------------------- */
    public static final int LABEL_LONG_WRAP = 0;
    public static final int LABEL_LONG_DOT  = 1;

    /* ---------------- eventos (lv_event_code_t) ----------------------- */
    public static final int EVENT_PRESSED   = 1;
    public static final int EVENT_PRESSING  = 2;
    public static final int EVENT_CLICKED   = 7;
    public static final int EVENT_RELEASED  = 8;

    /* ---------------- pantalla y objetos ------------------------------ */

    /** Handle del screen activo. */
    public static native int screen();

    public static native int objCreate(int parent);
    public static native int btnCreate(int parent);
    public static native int labelCreate(int parent);
    public static native int imgCreate(int parent);
    public static native int barCreate(int parent);

    public static native void objDel(int h);
    public static native void objClean(int h);
    public static native void scrLoad(int h);

    /* ---------------- geometria --------------------------------------- */

    public static native void objSetPos(int h, int x, int y);
    public static native void objSetSize(int h, int w, int height);
    public static native void objSetWidth(int h, int w);
    public static native void objSetHeight(int h, int height);
    public static native void objSetAlign(int h, int align);
    public static native void objMoveBackground(int h);
    public static native void objAddFlag(int h, int flag);
    public static native void objClearFlag(int h, int flag);
    public static native void objRemoveStyleAll(int h);

    /* ---------------- estilos ----------------------------------------- */

    public static native void setBgColor(int h, int rgb, int selector);
    public static native void setBgOpa(int h, int opa, int selector);
    public static native void setRadius(int h, int radius, int selector);
    public static native void setBorderColor(int h, int rgb, int selector);
    public static native void setBorderWidth(int h, int width, int selector);
    public static native void setPadAll(int h, int pad, int selector);

    /* ---------------- widgets ----------------------------------------- */

    public static native void labelSetText(int h, String text);
    public static native void labelSetFont(int h, int font);
    public static native void labelSetColor(int h, int rgb, int selector);
    public static native void labelSetAlign(int h, int align);
    public static native void labelSetLongMode(int h, int mode);

    public static native void barSetValue(int h, int value);
    public static native void barSetRange(int h, int min, int max);

    /* ---------------- eventos ----------------------------------------- */

    /** 1 si hay un evento pendiente en la cola. */
    public static native int pollEvent();

    public static native int eventCode();
    public static native int eventWidget();
    public static native int eventPointX();
    public static native int eventPointY();
    public static native void eventPop();

    /* ---------------- applets ----------------------------------------- */

    /** Abre una vista de app (en esta fase solo deja constancia en serie). */
    public static native int appOpen(String nombre);
}
