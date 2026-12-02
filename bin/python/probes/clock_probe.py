import time

for i in range(6):
    print("CLOCK", i, "ms", time.ticks_ms(), "us", time.ticks_us(), "s", time.time())
    time.sleep(1)
print("CLOCK end")
