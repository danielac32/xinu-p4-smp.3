"""Parar reproduccion MP3 en segundo plano."""
import audio
print('stopped' if audio.music_stop() else 'not_playing')
