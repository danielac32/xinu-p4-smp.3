"""Ejemplo de os sobre la FAT: mkdir, chdir, stat, listdir, remove, rmdir."""

import os

BASE = "/apps/bin/python"
DIR = BASE + "/os_demo"
FILE = DIR + "/datos.txt"


def show_list(path):
    print("OS listdir", path, "=", os.listdir(path))


print("OS start cwd=", os.getcwd())
print("OS mkdir", DIR)
try:
    os.mkdir(DIR)
except OSError as e:
    print("OS mkdir (ya existia?)", e)

show_list(BASE)

print("OS chdir", DIR)
os.chdir(DIR)
print("OS cwd ahora=", os.getcwd())

with open("datos.txt", "w") as f:
    f.write("linea 1\nlinea 2\n")
print("OS escrito datos.txt")

st = os.stat("datos.txt")
print("OS stat size=", st[6], "mode=", st[0])

with open("datos.txt", "r") as f:
    print("OS leido=", repr(f.read()))

show_list(".")
os.remove("datos.txt")
print("OS remove datos.txt")
show_list(".")

os.chdir(BASE)
print("OS cwd vuelta=", os.getcwd())
os.rmdir(DIR)
print("OS rmdir", DIR)
show_list(BASE)
print("OS fin")
