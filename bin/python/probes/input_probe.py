import time

print("INPUT READY")
s = input()
print("INPUT GOT", repr(s), "ms", time.ticks_ms(), "us", time.ticks_us())
print("INPUT end")
