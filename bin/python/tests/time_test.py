"""Ejemplo de time: ticks, sleep y diferencias."""

import time

print("TIME time()=", time.time())
print("TIME time_ns()=", time.time_ns())

t0 = time.ticks_ms()
print("TIME ticks_ms inicio=", t0)
time.sleep_ms(250)
t1 = time.ticks_ms()
print("TIME ticks_ms fin=", t1)
print("TIME ticks_diff=", time.ticks_diff(t1, t0), "ms")

u0 = time.ticks_us()
time.sleep_us(1000)
u1 = time.ticks_us()
print("TIME ticks_us diff=", time.ticks_diff(u1, u0), "us")

for i in range(3):
    print("TIME tick", i, time.ticks_ms())
    time.sleep_ms(100)

print("TIME fin")
