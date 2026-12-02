"""compile/exec/import en este port MicroPython/Xinu.

- compile() builtin: NO disponible en este build (NameError).
- exec(str|code, ns): SI disponible.
- import de .py desde sys.path / dir del script: SI disponible.
"""

# exec de string
ns = {}
exec("x = 2 + 3\nprint('exec x=', x)", ns)
print("ns x", ns["x"])

# cargar otro .py y usar sus funciones/clases desde namespace
with open("/usr/share/python/lib/mylib.py") as f:
    code = f.read()
ns2 = {}
exec(code, ns2)
print("mylib.add via exec", ns2["add"](2, 3))

# import normal (recomendado)
import mylib
print("mylib.add via import", mylib.add(4, 5))
