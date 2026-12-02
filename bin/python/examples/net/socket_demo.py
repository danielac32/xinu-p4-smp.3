"""Demo socket estándar (cuando esté disponible en el port)."""
try:
    import socket
except Exception as e:
    print("socket no disponible:", e)
    raise SystemExit

# UDP ejemplo
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
try:
    s.bind(("0.0.0.0", 12345))
    print("udp bound")
finally:
    s.close()
