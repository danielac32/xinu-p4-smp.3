import serial,time,sys
s=serial.Serial('/dev/ttyACM0',115200,timeout=0.2,exclusive=True)
s.write(b'\n');s.write(b'svc\n')
t0=time.time();b=b''
while time.time()-t0<10:
 d=s.read(4096)
 if d:b+=d
sys.stdout.write(repr(b.decode("utf-8","replace")))
s.close()
