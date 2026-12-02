"""Reproducir MP3 en segundo plano: python music_play.py /music/tema.mp3 [vol]"""
import sys, audio

if len(sys.argv) < 2:
    print('uso: music_play.py /music/tema.mp3 [vol]')
    raise SystemExit(1)

path = sys.argv[1]
vol = int(sys.argv[2]) if len(sys.argv) > 2 else 75
audio.music_play(path, vol)
print('music_play', path, 'vol', vol)
