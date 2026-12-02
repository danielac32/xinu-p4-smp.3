"""Prueba minima: import de un modulo que vive en la misma carpeta FAT."""

import mylib

print("TEST: inicio")
print("TEST:", mylib.greet("Xinu"))
print("TEST: 2 + 3 =", mylib.add(2, 3))
print("TEST: fin")
