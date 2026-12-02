import time

u0 = time.ticks_us()
time.sleep_ms(250)
u1 = time.ticks_us()
print("SLEEP ms250 usdiff", time.ticks_diff(u1, u0))

m0 = time.ticks_ms()
time.sleep_ms(250)
m1 = time.ticks_ms()
print("SLEEP ms250 msdiff", time.ticks_diff(m1, m0))

m0 = time.ticks_ms()
time.sleep(1)
m1 = time.ticks_ms()
print("SLEEP s1 msdiff", time.ticks_diff(m1, m0))

print("SLEEP end")
