"""Servidor HTTP estático (esqueleto): sirve una página HTML en memoria.

Uso en placa:
  python /usr/share/python/examples/net/http_static.py [puerto]
Prueba:
  curl http://<ip>:8080/
"""
import socket, sys

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 8080

HTML = """<!doctype html>
<html><head><meta charset="utf-8"><title>Xinu HTTP</title></head>
<body>
  <h1>Hola desde Xinu + MicroPython</h1>
  <p>Servidor HTTP estático funcional.</p>
</body></html>
"""

srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
try:
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
except Exception:
    pass
srv.bind(("0.0.0.0", PORT))
srv.listen(3)
print("http_static: http://0.0.0.0:%d/" % PORT)

while True:
    c, addr = srv.accept()
    try:
        req = c.recv(1024)
        head = "HTTP/1.0 200 OK\r\nContent-Type: text/html; charset=utf-8\r\n"
        head += "Content-Length: %d\r\nConnection: close\r\n\r\n" % len(HTML)
        c.send(head.encode() + HTML.encode())
    except Exception as e:
        print("err", e)
    finally:
        try: c.close()
        except: pass
