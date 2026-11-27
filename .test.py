import serial,time,sys
s=serial.Serial('/dev/ttyACM0',115200,timeout=0.2,exclusive=True)
def rd(t):
 t0=time.time();b=b''
 while time.time()-t0<t:
  d=s.read(4096)
  if d: b+=d;sys.stdout.write(d.decode("utf-8","replace"));sys.stdout.flush()
 return b
s.write(b'\n');rd(3)
s.write(b'svc\n');rd(5)
s.write(b'svc status httpd\n');rd(3)
s.write(b'wifi leave\n');rd(5)
s.write(b'ESPERANDO\n');rd(45)
s.write(b'ifconfig\n');rd(5)
s.write(b'svc\n');rd(5)
s.close()
