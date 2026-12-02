#!/usr/bin/env python3
"""Biblioteca Python para el audio del port Xinu ESP32-P4.

Envuelve los comandos de la shell serie (`audio ...`) en una API Python:
grabacion, reproduccion, MP3 y playlist.

Uso:
    from p4audio import AudioError, XinuAudio

    audio = XinuAudio()
    info = audio.record(3000)
    audio.playback(duration_ms=info.duration_ms)
    status = audio.play_mp3("/music/tema.mp3", volume=80)
    audio.stop_music()
    audio.close()
"""
from __future__ import annotations

import re
import time
from dataclasses import dataclass
from typing import Optional, Sequence

import serial

DEFAULT_PORT = "/dev/ttyACM0"
DEFAULT_BAUD = 115200
DEFAULT_TIMEOUT = 3.0
MP3_VOLUME_DEFAULT = 80
REC_MAX_MS = 30000
AUDIO_BYTES_PER_MS = 192


class AudioError(RuntimeError):
    """Error de hardware o de consola."""


@dataclass(frozen=True)
class RecordInfo:
    duration_ms: int
    peak: int
    peak_percent: int
    peak_left: int
    peak_right: int
    slot: str
    dropped: int
    envelope: tuple[int, ...] = ()


@dataclass(frozen=True)
class MusicStatus:
    state: str
    path: Optional[str] = None
    position_ms: Optional[int] = None
    duration_ms: Optional[int] = None
    volume: Optional[int] = None


class XinuAudio:
    """Cliente serie para los comandos de audio de la shell Xinu."""

    def __init__(
        self,
        port: str = DEFAULT_PORT,
        baud: int = DEFAULT_BAUD,
        timeout: float = DEFAULT_TIMEOUT,
        exclusive: bool = True,
    ) -> None:
        self.port = port
        self.baud = baud
        self.timeout = timeout
        try:
            self.ser = serial.Serial(port, baud, timeout=0.2, exclusive=exclusive)
        except serial.SerialException as exc:
            raise AudioError(f"no se pudo abrir {port}: {exc}") from exc
        self.t0 = time.time()

    def close(self) -> None:
        self.ser.close()

    def _write(self, text: str) -> None:
        if text:
            self.ser.write((text + "\n").encode())
            self.ser.flush()

    def _read_for(self, seconds: float) -> str:
        end = time.time() + max(0.0, seconds)
        chunks: list[str] = []
        while time.time() < end:
            data = self.ser.read(4096)
            if not data:
                continue
            chunks.append(data.decode("utf-8", "replace"))
        return "".join(chunks)

    def _command(self, cmd: str, timeout: Optional[float] = None) -> str:
        self._write(cmd)
        return self._read_for(timeout or self.timeout)

    @staticmethod
    def _parse_music(out: str) -> MusicStatus:
        if "music: sonando" in out:
            m = re.search(
                r"music: sonando\s+(?P<path>.+?)\s+(?P<pos>\d+):(?P<pseg>\d+)\s*/\s*"
                r"(?P<tot>\d+):(?P<tseg>\d+)\s+(?P<vol>\d+)\s*%",
                out,
            )
            if not m:
                return MusicStatus(state="playing")
            position_ms = (int(m.group("pos")) * 60 + int(m.group("pseg"))) * 1000
            duration_ms = (int(m.group("tot")) * 60 + int(m.group("tseg"))) * 1000
            return MusicStatus(
                state="playing",
                path=m.group("path"),
                position_ms=position_ms,
                duration_ms=duration_ms,
                volume=int(m.group("vol")),
            )

        if "music: parado" in out:
            return MusicStatus(state="stopped")

        if "music: fin" in out:
            return MusicStatus(state="stopped")

        if (
            "music: no se puede abrir" in out
            or "music: no se pudo crear" in out
            or "music: no se pudo montar" in out
        ):
            return MusicStatus(state="error")

        return MusicStatus(state="unknown")

    def music_status(self, timeout: Optional[float] = None) -> MusicStatus:
        out = self._command("audio music", timeout=timeout or 2.0)
        return self._parse_music(out)

    def play_mp3(
        self,
        path: str,
        volume: int = MP3_VOLUME_DEFAULT,
        timeout: float = 3.0,
    ) -> MusicStatus:
        out = self._command(f"audio music {path} {volume}", timeout=timeout)
        status = self.music_status(timeout=2.0)
        if status.state == "error" or "music: no se puede abrir" in out:
            raise AudioError(f"no se pudo reproducir {path}: {out.strip()}")
        return status

    def stop_music(self, timeout: float = 3.0) -> str:
        return self._command("audio music stop", timeout=timeout)

    def record(self, ms: int = 3000) -> RecordInfo:
        if not 1 <= ms <= REC_MAX_MS:
            raise ValueError(f"duracion fuera de 1..{REC_MAX_MS} ms")

        out = self._command(f"audio rec {ms}", timeout=max(self.timeout, ms / 1000 + 2.0))

        m = re.search(r"rec:\s+([\d]+),([\d]+) s grabados, pico", out)
        if not m:
            raise AudioError(f"no se pudo parsear la grabacion: {out.strip()}")

        duration_ms = int(m.group(1)) * 1000 + int(m.group(2)) * 10
        m = re.search(r"pico (\d+) / 32767 \((\d+) %\)", out)
        if not m:
            raise AudioError(f"no se pudo parsear el pico: {out.strip()}")

        peak = int(m.group(1))
        peak_percent = int(m.group(2))
        m = re.search(r"pico izq (\d+), der (\d+) \(([^)]+)\)", out)
        if not m:
            raise AudioError(f"no se pudo parsear los picos por slot: {out.strip()}")

        peak_left = int(m.group(1))
        peak_right = int(m.group(2))
        slot = m.group(3)

        dropped = 0
        m = re.search(r"(\d+) tramas perdidas", out)
        if m:
            dropped = int(m.group(1))

        return RecordInfo(
            duration_ms=duration_ms,
            peak=peak,
            peak_percent=peak_percent,
            peak_left=peak_left,
            peak_right=peak_right,
            slot=slot,
            dropped=dropped,
        )

    def playback(self, duration_ms: Optional[int] = None, timeout: Optional[float] = None) -> str:
        if duration_ms is not None:
            read_timeout = timeout if timeout is not None else duration_ms / 1000 + 2.0
        else:
            read_timeout = timeout if timeout is not None else max(self.timeout, 25.0)
        return self._command("audio loop", timeout=read_timeout)

    def play_wav(self, path: str, timeout: float = 30.0) -> str:
        return self._command(f"audio play {path}", timeout=timeout)

    def play_playlist(
        self,
        paths: Sequence[str],
        volume: int = MP3_VOLUME_DEFAULT,
        stop_between: bool = True,
        track_timeout: float = 3.0,
    ) -> list[MusicStatus]:
        if not paths:
            return []

        statuses: list[MusicStatus] = []
        for i, path in enumerate(paths):
            if stop_between and i > 0:
                self.stop_music()
            statuses.append(self.play_mp3(path, volume=volume, timeout=track_timeout))
        return statuses
