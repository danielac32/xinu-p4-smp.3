#!/usr/bin/env python3
"""xsh.py - consola serie de la placa Xinu ESP32-P4.

Sustituye a los scripts sueltos que se fueron acumulando en la raiz
(.serial.py, .ps.py, .ifc.py, .bootlog.py, .recompile.py, ...).  Abre el
puerto UNA vez, manda los comandos con su ventana de lectura y opcionalmente
guarda todo en un log.

Uso basico:

    tools/xsh.py -c ifconfig -t 3 -c ps -t 3
    tools/xsh.py "audio" -t 2 "audio music /music/tema.mp3" -t 1
    tools/xsh.py --read 60 --log /tmp/boot.log
    tools/xsh.py --prompt -c "svc" -t 5

Notas:

- El puerto es exclusivo: si cutecom/telnet lo tienen abierto, falla.  Abrir
  el puerto NO resetea la placa; usa `make flash`, el comando `reset` o
  esptool para reiniciar.
- Hay que usar un Python con pyserial; en este PC:
  /home/daniel/esp-idf-py/bin/python tools/xsh.py ...
- La ventana `-t/--timeout` es el tiempo MAXIMO de lectura por comando, no una
  espera fija: el script sigue en cuanto pasa ese tiempo.
"""
from __future__ import annotations

import argparse
import os
import sys
import time
from pathlib import Path

try:
    import serial
except ImportError:  # pragma: no cover - depende del Python del sistema
    # El `python3` del sistema no siempre tiene pyserial.  Si existe el Python
    # del SDK, reejecutamos con el para que `tools/xsh.py` funcione tal cual.
    alt = "/home/daniel/esp-idf-py/bin/python"
    if os.path.exists(alt) and os.path.realpath(sys.executable) != os.path.realpath(alt):
        os.execv(alt, [alt, os.path.abspath(__file__), *sys.argv[1:]])
    sys.stderr.write(
        "xsh.py: falta pyserial.\n"
        "Usa el Python del SDK: /home/daniel/esp-idf-py/bin/python tools/xsh.py ...\n"
    )
    raise SystemExit(2)


def decode(data: bytes) -> str:
    return data.decode("utf-8", "replace")


class Console:
    def __init__(self, port: str, baud: int, log_path: str | None,
                 timestamps: bool) -> None:
        self.t0 = time.time()
        self.log = open(log_path, "a", encoding="utf-8") if log_path else None
        self.timestamps = timestamps
        self._pending = ""
        try:
            self.ser = serial.Serial(port, baud, timeout=0.2, exclusive=True)
        except serial.SerialException as exc:
            sys.stderr.write(
                f"xsh.py: no se puede abrir {port}: {exc}\n"
                "Comprueba que ningun otro proceso lo tenga abierto "
                "(fuser -v /dev/ttyACM0).\n"
            )
            raise SystemExit(3)

    def close(self) -> None:
        try:
            self.ser.close()
        finally:
            if self.log:
                self.log.close()

    def _write(self, text: str) -> None:
        if not text:
            return
        if self.timestamps:
            for line in text.splitlines(keepends=True):
                stamp = f"{time.time() - self.t0:7.2f}| "
                sys.stdout.write(stamp + line)
                if self.log:
                    self.log.write(stamp + line)
        else:
            sys.stdout.write(text)
            if self.log:
                self.log.write(text)
        sys.stdout.flush()
        if self.log:
            self.log.flush()

    def read_for(self, seconds: float) -> str:
        """Lee durante `seconds` segundos y devuelve el texto recibido."""
        end = time.time() + max(0.0, seconds)
        out: list[str] = []
        while time.time() < end:
            data = self.ser.read(4096)
            if data:
                text = decode(data)
                out.append(text)
                self._write(text)
        return "".join(out)

    def wait_prompt(self, seconds: float) -> bool:
        """Espera a ver `xsh$` (o el tiempo maximo)."""
        end = time.time() + max(0.0, seconds)
        acc = ""
        while time.time() < end:
            data = self.ser.read(4096)
            if not data:
                continue
            text = decode(data)
            acc += text
            self._write(text)
            if "xsh$" in acc:
                return True
        return False

    def command(self, cmd: str, seconds: float) -> str:
        self.ser.write((cmd + "\n").encode())
        self.ser.flush()
        return self.read_for(seconds)


def build_parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(
        description="Consola serie de Xinu ESP32-P4 (reemplaza los .py sueltos).",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=__doc__,
    )
    p.add_argument("commands", nargs="*", help="comandos posicionales")
    p.add_argument("-c", "--command", action="append", default=[],
                   help="comando a enviar (repetible)")
    p.add_argument("-t", "--timeout", type=float, default=3.0,
                   help="ventana de lectura por comando (def. 3 s)")
    p.add_argument("-r", "--read", type=float, default=None,
                   help="solo leer N segundos (arranque/log)")
    p.add_argument("--prompt", action="store_true",
                   help="esperar el prompt xsh$ antes de mandar comandos")
    p.add_argument("--prompt-timeout", type=float, default=30.0,
                   help="maximo a esperar el prompt (def. 30 s)")
    p.add_argument("--wait", type=float, default=0.4,
                   help="drenaje inicial en segundos (def. 0.4)")
    p.add_argument("--cmd-file", metavar="FICHERO",
                   help="fichero con un comando por linea (# = comentario)")
    p.add_argument("--log", metavar="FICHERO", help="guardar la salida en un log")
    p.add_argument("--timestamps", action="store_true",
                   help="prefijar cada linea con segundos desde el inicio")
    p.add_argument("-p", "--port", default="/dev/ttyACM0")
    p.add_argument("-b", "--baud", type=int, default=115200)
    return p


def main(argv: list[str] | None = None) -> int:
    args = build_parser().parse_args(argv)

    commands: list[str] = []
    if args.cmd_file:
        for line in Path(args.cmd_file).read_text(encoding="utf-8").splitlines():
            line = line.strip()
            if line and not line.startswith("#"):
                commands.append(line)
    commands.extend(args.command)
    commands.extend(args.commands)

    if args.read is None and not commands:
        build_parser().print_help()
        return 0

    con = Console(args.port, args.baud, args.log, args.timestamps)
    try:
        if args.wait > 0:
            con.read_for(args.wait)
        if args.prompt and not con.wait_prompt(args.prompt_timeout):
            sys.stderr.write("xsh.py: no aparecio el prompt xsh$\n")
            return 4
        if args.read is not None:
            con.read_for(args.read)
        for cmd in commands:
            con.command(cmd, args.timeout)
    except KeyboardInterrupt:
        sys.stderr.write("\nxsh.py: interrumpido\n")
        return 130
    finally:
        con.close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
