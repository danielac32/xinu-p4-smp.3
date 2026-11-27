# Servidor SSH y SFTP en Xinu ESP32-P4

Breve guía del servidor añadido sobre la pila TCP nativa, con wolfSSH embebido.

## Qué hay

- **SSH** (puerto 22): shell interactiva de Xinu, una hebra por sesión.
- **SFTP** (mismo puerto 22): subsistema `sftp` sobre el filesystem FAT de la microSD (`fatfs/`), con los mismos comandos que usan `ls`, `cat`, `cp`, `mkdir` y `rm` de `shell/`.
- Arranca solo desde `netboot` (`sshd`), y se puede parar/rearrancar con `sshd -h` / `sshd`.

## Credenciales

- usuario: `xinu`
- contraseña: `xinu`

Están en `include/ssh.h` (`SSH_USER`, `SSH_PASS`). La clave de host es una ECDSA P-256 embebida en `device/ssh/hostkey.h` (no hay sistema de ficheros en el arranque).

## Conexión

```sh
# Terminal interactiva
ssh -tt xinu@192.168.1.109          # password: xinu

# SFTP (NO usar -b: fuerza BatchMode y no pide password)
printf 'ls /\nput local.txt /remote.txt\nget /remote.txt copia.txt\nmkdir /prueba\nrm /remote.txt\n' \
  | sshpass -p xinu sftp -o StrictHostKeyChecking=no xinu@192.168.1.109
```

La primera conexión avisa de la huella de la clave: es normal, hay que aceptar con `yes`.

## Multiusuario

Hay **un único hilo escuchando** en el puerto 22: la pila TCP de Xinu no admite varios `open(..., TCP_PASSIVE)` en el mismo puerto. Por cada cliente conectado, el listener crea:

1. un hilo de sesión (`sshSession`) que hace el handshake y la autenticación;
2. una hebra `shell` con su propio dispositivo `SSH0..SSH3`.

Los descriptores `stdin/stdout/stderr` son **por hebra** (`thrtab[tid].fdesc[]`), así que varias shells simultáneas no se pisan la salida. El límite es `NSSH=4` dispositivos de sesión y `NTCP=12` ranuras TCP. `sshd -n 4` ya no crea cuatro listeners: el único listener atiende hasta cuatro clientes a la vez.

## Detalles del puerto (`WOLFSSH_USER_IO` / `WOLFSSH_USER_FILESYSTEM`)

- `lib/wolfssl/user_settings.h`: activa `WOLFSSH_SFTP`, `WOLFSSH_USER_IO`, `WOLFSSH_USER_FILESYSTEM`, `WOLFCRYPT_ONLY`, curvas/DH/AES-GCM/SHA2 y SP math.
- `lib/wolf/xinu_wolf_port.c`: `XMALLOC/XFREE/XREALLOC` sobre PSRAM, RNG de bring-up y `vsnprintf`/`strtok_r` que faltan en la libc de Xinu.
- `lib/wolf/myFilesystem.h` + `lib/wolf/xinu_sftp_fs.c`: traducen `WOPEN/WSTAT/WOPENDIR/WPREAD/WPWRITE/...` a `fl_fopen/fl_fread/fl_fwrite/fl_opendir/...`.
- `device/ssh/sshRead.c`: calca `telnetRead.c`/`telnetEcho()`: ensambla una **línea completa** (CR o LF) antes de entregársela a la shell, filtra no imprimibles, atiende backspace/Ctrl-D y hace **eco inmediato** de cada tecla. El CR de Enter se normaliza a `\n` y se descarta el LF de un CRLF. Sin el ensamblado de línea, `lexan()` daría `Syntax error.` tras cada tecla; sin el eco, el terminal parecería congelado.
- `device/ssh/sshWrite.c`: traduce `\n` a `\r\n`, igual que `telnetWrite.c`; `ssh -tt` pone el terminal local en modo raw y no lo hace por su cuenta.

## Verificación hecha en placa

- `ssh -tt` desde un PTY real: banner alineado, sin `Syntax error.`, `help`, `power`, `psram` correctos.
- 4 sesiones SSH simultáneas: cada una recibe su propia salida (`echo USER0..USER3`).
- SFTP: `pwd`, `ls`, `put`, `get` (contenido idéntico), `mkdir`, `rmdir`, `rm`.
- `sshd -h` libera listener, sesiones y dispositivos; se puede volver a arrancar.

## Limitaciones

- La FAT no tiene permisos, uid/gid, fechas ni links: `chmod`/`chown`/`setstat`/`link` devuelven *unsupported*.
- La clave de host va en la imagen y el RNG actual es de bring-up (`rdcycle` + xorshift); antes de usar esto en producción hay que rotar la clave y enganchar el TRNG del ESP32-P4.
- Las credenciales son fijas de Single user; no hay gestión de usuarios.
