import os, shutil

base = "/tmp/shutil_demo"
try: os.mkdir("/tmp")
except: pass
try: shutil.rmtree(base)
except: pass
os.mkdir(base)
with open(base + "/a.txt", "w") as f:
    f.write("hola\n")
shutil.copy(base + "/a.txt", base + "/b.txt")
print("copy", open(base + "/b.txt").read().strip())
shutil.move(base + "/b.txt", base + "/c.txt")
print("exists b", "b.txt" in os.listdir(base))
print("exists c", "c.txt" in os.listdir(base))
shutil.rmtree(base)
print("clean", True)
