import os
base = "/apps/bin/python"
p = base + "/mpy_test.txt"
print("T OPENW")
f = open(p, "w")
f.write("hola mpy\n")
f.close()
print("T OPENR")
f = open(p, "r")
print("T READ", f.read())
f.close()
st = os.stat(p)
print("T STAT", st[6])
print("T LIST", os.listdir(base))
os.mkdir(base + "/mpy_dir")
print("T MKDIR", os.listdir(base))
os.remove(p)
print("T REMOVE", os.listdir(base))
print("T END")
