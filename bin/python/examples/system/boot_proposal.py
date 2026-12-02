"""Propuesta: boot.py para reemplazar boot.tvm (requiere cambio en kernel boot).

Equivalente a kernel-scripts/boot.tvm, pero en Python.
Necesita que bootScriptTask/main llame a Python en vez de tinyvm,
o que se agregue un runner Python equivalente.
"""
import system

print("=== Arranque Xinu P4 (python) ===")
system.svc_start("boot")       # bloqueante en C? depende impl
system.svc_start("netboot")
system.svc_start("ui-dash")
system.svc_start("shell")
system.svc_wait("netboot")
system.svc_start("wifiwatch")
system.svc_start("netready")
for s in ["sshd","telnetd","httpd","udpserver","seguridad"]:
    try:
        system.svc_start(s)
    except Exception as e:
        print("svc err", s, e)
print("=== arranque completo ===")
