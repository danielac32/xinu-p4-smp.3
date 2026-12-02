"""Demo de módulos de dispositivos Xinu expuestos a Python."""
import power, touch, audio

print("power.percent", power.percent())
print("power.info", power.info())

print("touch.type", touch.type())
print("touch.read", touch.read())  # [(x,y,id), ...]

print("audio.volume", audio.volume())
print("audio.stat", audio.stat())
# audio.volume(75)
# audio.play_mp3('/music/tema.mp3', 75)
# audio.record(True); data = audio.read(19200); audio.record(False)
