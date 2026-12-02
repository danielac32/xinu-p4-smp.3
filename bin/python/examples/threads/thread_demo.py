"""Ejemplos de hilos en MicroPython/Xinu (_thread)."""
import _thread
import time

lock = _thread.allocate_lock()
counter = 0

def worker(n, loops):
    global counter
    for i in range(loops):
        lock.acquire()
        counter += 1
        c = counter
        lock.release()
        print("worker", n, "iter", i, "counter", c)
        time.sleep_ms(50)

print("main: start")
t1 = _thread.start_new_thread(worker, (1, 3))
t2 = _thread.start_new_thread(worker, (2, 3))

# espera simple
for _ in range(40):
    lock.acquire()
    done = counter >= 6
    lock.release()
    if done:
        break
    time.sleep_ms(50)

print("main: done", counter)
