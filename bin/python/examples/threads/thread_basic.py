"""Hilo básico con _thread."""
import _thread, time

def tarea(nombre, n):
    for i in range(n):
        print("hola desde", nombre, i)
        time.sleep_ms(100)

_thread.start_new_thread(tarea, ("hilo-1", 3))
for i in range(3):
    print("main", i)
    time.sleep_ms(120)
time.sleep_ms(500)
print("fin")
