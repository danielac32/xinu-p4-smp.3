#!/usr/bin/env python3
"""Servidor HTTP minimo en Python sobre socket Xinu.

Un hilo de aceptacion mantiene un loop para servir archivos desde la SD.
Prueba: curl http://172.16.0.117:8080/index.html
"""
import socket
import _thread
import time

HOST = "0.0.0.0"
PORT = 8080
ROOT = "/music"
INDEX = "/music/index.html"


def _content_type(path):
    if path.endswith(".html") or path.endswith(".htm"):
        return "text/html; charset=utf-8"
    if path.endswith(".mp3"):
        return "audio/mpeg"
    if path.endswith(".png"):
        return "image/png"
    if path.endswith(".jpg") or path.endswith(".jpeg"):
        return "image/jpeg"
    if path.endswith(".css"):
        return "text/css"
    if path.endswith(".js"):
        return "application/javascript"
    if path.endswith(".json"):
        return "application/json"
    return "application/octet-stream"


def _handle(c, addr):
    try:
        req = c.recv(1024)
        line = req.split(b"\r\n")[0] if req else b""
        parts = line.split(b" ")
        if len(parts) < 2:
            c.send(b"HTTP/1.0 400 Bad Request\r\nContent-Length: 0\r\n\r\n")
            return

        raw_path = parts[1].decode("utf-8", "replace")
        url_path = raw_path.split("?")[0] or "/"
        if url_path == "/":
            path = INDEX
        elif url_path.startswith(ROOT + "/"):
            path = url_path
        else:
            path = ROOT + url_path

        f = open(path, "rb")
        data = f.read()
        f.close()

        head = (
            "HTTP/1.0 200 OK\r\n"
            "Content-Type: " + _content_type(path) + "\r\n"
            "Content-Length: " + str(len(data)) + "\r\n"
            "\r\n"
        )
        c.send(head.encode("utf-8") + data)
    except Exception:
        try:
            c.send(b"HTTP/1.0 404 Not Found\r\nContent-Length: 0\r\n\r\n")
        except Exception:
            pass
    finally:
        try:
            c.close()
        except Exception:
            pass


def server():
    srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    srv.bind((HOST, PORT))
    srv.listen(5)
    print("http: listen", (HOST, PORT))
    while True:
        c, addr = srv.accept()
        print("http: conn", addr)
        t = _thread.start_new_thread(_handle, (c, addr))


_thread.start_new_thread(server, ())

while True:
    time.sleep_ms(1000)
