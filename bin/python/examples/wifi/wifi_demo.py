"""Ejemplo: estado WiFi/red (módulo wifi, estilo power)."""
import wifi

print("link", wifi.link())
print("ip", wifi.ip())
print("signal", wifi.signal())
# signal() -> {'link': bool, 'rssi': int, 'channel': int, 'quality': 0..100|-1}
