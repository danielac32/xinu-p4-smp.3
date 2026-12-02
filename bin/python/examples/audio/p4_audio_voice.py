#!/usr/bin/env python3
"""Graba con el micro y reproduce con el device de audio (`audio loop`)."""
from __future__ import annotations

import argparse
import sys
from pathlib import Path

sys.path.append(str(Path(__file__).resolve().parent.parent.parent / "lib"))

from p4audio import AudioError, XinuAudio


def main(record_ms: int = 3000, playback_ms: int | None = None) -> int:
    audio = XinuAudio()
    try:
        info = audio.record(record_ms)
        print(f"rec:      {info.duration_ms} ms, pico {info.peak} / 32767 ({info.peak_percent} %)")
        print(f"rec:      pico izq {info.peak_left}, der {info.peak_right} ({info.slot})")
        print(f"rec:      {info.dropped} tramas perdidas")
        audio.playback(duration_ms=info.duration_ms if playback_ms is None else playback_ms)
    except (AudioError, OSError) as exc:
        print(f"p4_audio_voice: {exc}")
        return 1
    finally:
        audio.close()
    return 0


if __name__ == "__main__":
    parser = argparse.ArgumentParser(
        description="Graba con el micro y reproduce con `audio loop`.",
    )
    parser.add_argument("--record-ms", type=int, default=3000, help="duracion de la grabacion (1..30000)")
    parser.add_argument("--playback-ms", type=int, default=None, help="duracion de la reproduccion (opcional)")
    args = parser.parse_args()
    raise SystemExit(main(args.record_ms, args.playback_ms))
