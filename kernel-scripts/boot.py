# boot.py - arranque de Xinu ESP32-P4 con MicroPython.
# Equivalente a boot.tvm. Usa system.svc_start/svc_wait.

import system

print("=== Arranque Xinu P4 (python) ===")

# boot es bloqueante: el splash termina antes de crear la UI.
system.svc_start("boot")

# Red en segundo plano, dashboard y consola.
system.svc_start("netboot")
system.svc_start("ui-dash")
system.svc_start("shell")

# netboot termina cuando ETH0 tiene IP.
system.svc_wait("netboot")
system.svc_start("wifiwatch")

# netready bloquea hasta IP.
system.svc_start("netready")

for name in ["sshd", "telnetd", "httpd", "udpserver", "seguridad"]:
    try:
        system.svc_start(name)
    except Exception as e:
        print("boot: svc err", name, e)

print("=== arranque completo ===")
