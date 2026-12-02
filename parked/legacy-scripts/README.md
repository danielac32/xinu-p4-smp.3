# Scripts retirados de la raíz

Estos ficheros estaban sueltos en la raíz y se usaron durante el bring-up
(serial, TinyVM, WiFi, servicios, pruebas puntuales). **No están referenciados
por el build ni por la documentación.**

Se conservan aquí como histórico. Para el uso diario usa
[`../../tools/xsh.py`](../../tools/xsh.py):

```sh
tools/xsh.py -c ifconfig -t 3 -c ps -t 3
tools/xsh.py --read 60 --log /tmp/boot.log
```

Contenido:

- `.serial.py`, `.ps.py`, `.ifc.py`, `.netmanual.py`, `.simple.py`, `.raw.py`,
  `.sshstart.py`, `.svc_after.py`, `.svctest*.py`, `.test.py`, `.wifileave.py`:
  variantes de "abrir el puerto y mandar comandos".
- `.bootlog.py`: leer el arranque durante 110 s.
- `.compile_bc.py`, `.compile_tvm.py`, `.recompile*.py`, `.runvm.py`,
  `.run_services_tvm.py`: compilar/ejecutar bytecode TinyVM.
- `.fix.py`: parche puntual sobre `shell/xsh_netboot.c` (ya no aplica).
- `.p.py`, `.patch_wifi_tmp.py`: pruebas de una línea.
- `.vm_old`, `.vm_mid`: fragmentos viejos de la VM, sustituidos por
  `system/services.c`.
- `.bootlog.txt`, `.build*.log`, `.ps.log`, `.test*.log`: salidas de esas
  pruebas.

Si no se necesitan, se pueden borrar sin afectar al build.
