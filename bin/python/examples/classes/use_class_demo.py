"""Usar una clase definida en otro .py (patrón dashboard/apps.py)."""

# Opción recomendada: import normal
import myclass

c = myclass.Contador(10)
print(c)
print("inc", c.inc())
print("inc 5", c.inc(5))
print("dec", c.dec(2))
print("saluda", myclass.saluda("xinu"))

# También funciona: from ... import ...
from myclass import Contador
c2 = Contador(0)
print("c2", c2.inc(3))
