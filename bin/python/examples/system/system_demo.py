"""Ejemplo: procesos/memoria/uptime (módulo system)."""
import system

print("uptime_s", system.uptime())
print("mem", system.mem())
for p in system.ps()[:10]:
    print(p["tid"], p["name"], p["state"], p["prio"])
# system.kill(tid)  # matar proceso
