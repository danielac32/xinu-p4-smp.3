import serial,time,sys
s=serial.Serial('/dev/ttyACM0',115200,timeout=0.2,exclusive=True)
def rd(t):
 t0=time.time();b=b''
 while time.time()-t0<t:
  d=s.read(4096)
  if d:b+=d;sys.stdout.write(d.decode("utf-8","replace"));sys.stdout.flush()
 return b
s.write(b'\n');rd(2)
s.write(b'svc start sshd\n');rd(4)
s.write(b'svc start httpd\n');rd(4)
s.write(b'svc start telnetd\n');rd(4)
s.write(b'svc start udpserver\n');rd(4)
s.write(b'ps\n');rd(4)
s.close()
