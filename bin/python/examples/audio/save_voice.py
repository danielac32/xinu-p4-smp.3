"""Grabar voz y guardar en SD: python save_voice.py [ms] [ruta.raw]"""
import sys, audio

ms = int(sys.argv[1]) if len(sys.argv) > 1 else 3000
path = sys.argv[2] if len(sys.argv) > 2 else '/music/mi_voz.raw'
print('save_voice', ms, 'ms', '->', path)
n = audio.capture(path, ms)
print('saved', path, 'bytes', n)
