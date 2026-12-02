import serial,time,sys
s=serial.Serial('/dev/ttyACM0',115200,timeout=0.2,exclusive=True)
t0=time.time();b=b''
while time.time()-t0<110:
 d=s.read(4096)
 if d:b+=d
sys.stdout.write(b.decode("utf-8","replace"))
s.close()
