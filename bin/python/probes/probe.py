import os

p = "/apps/bin/python/probe.txt"
base = "/apps/bin/python"

print("P A")
try:
    f = open(p, "w")
    print("P B open-w")
    f.write("abc\n")
    print("P C write")
    f.close()
    print("P D close")
except Exception as e:
    print("P E openw", repr(e))

try:
    print("P F stat", os.stat(p))
except Exception as e:
    print("P G stat", repr(e))

try:
    f = open(p, "r")
    print("P H open-r")
    d = f.read()
    print("P I read", repr(d))
    f.close()
    print("P J close")
except Exception as e:
    print("P K openr", repr(e))

try:
    print("P L list", os.listdir(base))
except Exception as e:
    print("P M list", repr(e))

try:
    os.mkdir(base + "/probe_dir")
    print("P N mkdir")
except Exception as e:
    print("P O mkdir", repr(e))

try:
    print("P P list2", os.listdir(base))
except Exception as e:
    print("P Q list2", repr(e))

try:
    os.remove(p)
    print("P R remove")
except Exception as e:
    print("P S remove", repr(e))

print("P T end")
