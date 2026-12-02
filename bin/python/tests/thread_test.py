"""Ejemplo de _thread: dos hebras y un lock para esperar a que terminen."""

import _thread
import time

done = _thread.allocate_lock()
done.acquire()


def worker(name, n):
    for i in range(n):
        print("THREAD", name, "paso", i, "id", _thread.get_ident())
        time.sleep_ms(100)
    done.release()


print("THREAD main id=", _thread.get_ident())
_thread.start_new_thread(worker, ("A", 3))
print("THREAD lanzada A")

# acquire() espera a que worker() haga release().
done.acquire()
done.release()
print("THREAD A terminada")
print("THREAD fin")
