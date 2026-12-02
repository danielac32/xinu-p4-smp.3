"""Reproducir voz grabada: python play_voice.py [ruta.raw]"""
import sys, audio

path = sys.argv[1] if len(sys.argv) > 1 else '/music/mi_voz.raw'
print('play_voice', path)
audio.play_file(path)
print('ok')
