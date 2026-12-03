"""Hilos con lock compartido (_thread)."""
import _thread, time

lock = _thread.allocate_lock()
valor = 0

def inc(nombre, n):
    global valor
    for i in range(n):
        lock.acquire()
        valor += 1
        v = valor
        lock.release()
        if i % 50 == 0:
            print(nombre, i, "valor", v)
        time.sleep_ms(10)

_thread.start_new_thread(inc, ("A", 100))
_thread.start_new_thread(inc, ("B", 100))
for _ in range(200):
    time.sleep_ms(50)
    lock.acquire(); v = valor; lock.release()
    if v >= 200:
        break
time.sleep_ms(200)
lock.acquire(); v = valor; lock.release()
print("final", v)
