import serial,time,sys
s=serial.Serial('/dev/ttyACM0',115200,timeout=0.2,exclusive=True)
def rd(t):
 t0=time.time();b=b''
 while time.time()-t0<t:
  d=s.read(4096)
  if d:b+=d;sys.stdout.write(d.decode("utf-8","replace"));sys.stdout.flush()
 return b
s.write(b'\n');rd(2)
s.write(b'tinycc /boot.tvm -o /boot.bc\n');rd(5)
s.write(b'tinycc /services.tvm -o /services.bc\n');rd(5)
s.write(b'tinyvm /services.bc\n');rd(10)
s.close()
