"""Reproducir MP3: python play_mp3.py /music/tema.mp3 [vol]"""
import sys, audio

if len(sys.argv) < 2:
    print('uso: play_mp3.py /music/tema.mp3 [vol]')
    raise SystemExit(1)

path = sys.argv[1]
vol = int(sys.argv[2]) if len(sys.argv) > 2 else 75
print('play_mp3', path, 'vol', vol)
audio.play_mp3(path, vol)
print('ok')
