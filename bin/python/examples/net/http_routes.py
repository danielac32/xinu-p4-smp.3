"""Servidor HTTP con rutas simples (esqueleto API/HTML).

Uso en placa:
  python /usr/share/python/examples/net/http_routes.py [puerto]
Rutas:
  /           -> HTML
  /api/status -> JSON
  /api/hello  -> JSON
Prueba:
  curl http://<ip>:8081/
  curl http://<ip>:8081/api/status
"""
import socket, sys, time

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 8081

def send(c, status, ctype, body):
    if isinstance(body, str):
        body = body.encode()
    hdr = "HTTP/1.0 %s\r\nContent-Type: %s\r\nContent-Length: %d\r\nConnection: close\r\n\r\n" % (
        status, ctype, len(body))
    c.send(hdr.encode() + body)

def handle(c):
    req = c.recv(1024) or b""
    line = req.split(b"\r\n")[0]
    parts = line.split(b" ")
    path = parts[1].decode() if len(parts) > 1 else "/"
    path = path.split("?")[0]

    if path == "/":
        body = "<html><body><h1>Xinu Routes</h1><ul><li><a href='/api/status'>/api/status</a></li><li><a href='/api/hello'>/api/hello</a></li></ul></body></html>"
        send(c, "200 OK", "text/html; charset=utf-8", body)
    elif path == "/api/status":
        body = '{"ok":true,"uptime_s":%d}' % int(time.time())
        send(c, "200 OK", "application/json", body)
    elif path == "/api/hello":
        send(c, "200 OK", "application/json", '{"msg":"hola desde xinu"}')
    else:
        send(c, "404 Not Found", "application/json", '{"error":"not found"}')

srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
try:
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
except Exception:
    pass
srv.bind(("0.0.0.0", PORT))
srv.listen(3)
print("http_routes: http://0.0.0.0:%d/" % PORT)

while True:
    c, addr = srv.accept()
    try:
        handle(c)
    except Exception as e:
        try: send(c, "500 Internal Server Error", "text/plain", str(e))
        except: pass
    finally:
        try: c.close()
        except: pass
