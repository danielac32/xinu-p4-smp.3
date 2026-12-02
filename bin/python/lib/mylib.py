"""Modulo de ejemplo importado desde la FAT por test.py."""

NAME = "mylib"
VERSION = 3


def add(a, b):
    return a + b


def greet(who):
    return "hola " + who + " desde " + NAME + " v" + str(VERSION)
