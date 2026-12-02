"""Grabar voz y reproducir: python rec_voice.py [ms]"""
import sys, audio

ms = int(sys.argv[1]) if len(sys.argv) > 1 else 3000
path = '/music/_rec_tmp.raw'
print('rec_voice', ms, 'ms')
n = audio.capture(path, ms)
print('bytes', n)
audio.play_file(path)
print('ok')
