"""Servidor HTTP de archivos estáticos desde SD (esqueleto).

Uso en placa:
  python /usr/share/python/examples/net/http_files.py [puerto] [root]
Prueba:
  curl http://<ip>:8082/
  curl http://<ip>:8082/index.html
"""
import socket, sys

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 8082
ROOT = sys.argv[2] if len(sys.argv) > 2 else "/music"

def ctype(path):
    if path.endswith(".html") or path.endswith(".htm"): return "text/html; charset=utf-8"
    if path.endswith(".css"): return "text/css"
    if path.endswith(".js"): return "application/javascript"
    if path.endswith(".json"): return "application/json"
    if path.endswith(".png"): return "image/png"
    if path.endswith(".jpg") or path.endswith(".jpeg"): return "image/jpeg"
    if path.endswith(".txt"): return "text/plain; charset=utf-8"
    return "application/octet-stream"

def send(c, status, ct, body=b""):
    if isinstance(body, str): body = body.encode()
    hdr = "HTTP/1.0 %s\r\nContent-Type: %s\r\nContent-Length: %d\r\nConnection: close\r\n\r\n" % (
        status, ct, len(body))
    c.send(hdr.encode() + body)

def resolve(path):
    path = path.split("?")[0]
    if path == "/": return ROOT + "/index.html"
    if ".." in path: return None
    return ROOT + path

srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
try:
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
except Exception:
    pass
srv.bind(("0.0.0.0", PORT))
srv.listen(3)
print("http_files: root=%s http://0.0.0.0:%d/" % (ROOT, PORT))

while True:
    c, addr = srv.accept()
    try:
        req = c.recv(1024) or b""
        line = req.split(b"\r\n")[0]
        parts = line.split(b" ")
        path = parts[1].decode() if len(parts) > 1 else "/"
        fs = resolve(path)
        if not fs:
            send(c, "400 Bad Request", "text/plain", "bad path")
            continue
        try:
            with open(fs, "rb") as f:
                data = f.read()
            send(c, "200 OK", ctype(fs), data)
        except Exception:
            send(c, "404 Not Found", "text/plain", "not found: " + path)
    except Exception as e:
        try: send(c, "500 Internal Server Error", "text/plain", str(e))
        except: pass
    finally:
        try: c.close()
        except: pass
