"""Ejemplo de ficheros sobre la FAT: w, a, r, seek, stat y remove."""

import os

BASE = "/apps/bin/python"
P = BASE + "/fat_demo.txt"

print("FAT base=", BASE)

with open(P, "w") as f:
    f.write("primera\n")
print("FAT escrito w")

with open(P, "a") as f:
    f.write("segunda\n")
print("FAT escrito a")

with open(P, "r") as f:
    print("FAT read=", repr(f.read()))

with open(P, "r") as f:
    print("FAT readline1=", repr(f.readline()))
    print("FAT readline2=", repr(f.readline()))

with open(P, "r") as f:
    f.seek(8)
    print("FAT seek8=", repr(f.read()))

st = os.stat(P)
print("FAT stat size=", st[6], "mode=", st[0])
print("FAT listdir=", os.listdir(BASE))

os.remove(P)
print("FAT remove", P)
print("FAT fin")
