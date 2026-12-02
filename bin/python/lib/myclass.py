"""Módulo de ejemplo: clase reutilizable desde otros scripts."""

class Contador:
    def __init__(self, inicio=0):
        self.valor = inicio

    def inc(self, n=1):
        self.valor += n
        return self.valor

    def dec(self, n=1):
        self.valor -= n
        return self.valor

    def __repr__(self):
        return "<Contador valor=%s>" % self.valor


def saluda(nombre):
    return "hola " + str(nombre)
