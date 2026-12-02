"""Imports/librerías comunes en este port (probar individualmente si hay duda)."""
import sys, os, time, gc
print("sys.argv", sys.argv)
print("cwd", os.getcwd())
print("time.time", int(time.time()))
print("gc.collect", gc.collect())
print("modulos: struct, io, uos, _thread, platform, shutil, pathlib")
