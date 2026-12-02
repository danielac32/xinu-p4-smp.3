import time

a = time.ticks_ms()
time.sleep_ms(500)
b = time.ticks_ms()
print("NOPRINT a=", a, "b=", b, "diff=", time.ticks_diff(b, a))

u0 = time.ticks_us()
time.sleep_ms(500)
u1 = time.ticks_us()
print("NOPRINT usdiff=", time.ticks_diff(u1, u0))

a = time.ticks_ms()
b = time.ticks_ms()
print("NOPRINT immediate a=", a, "b=", b)
print("NOPRINT end")
