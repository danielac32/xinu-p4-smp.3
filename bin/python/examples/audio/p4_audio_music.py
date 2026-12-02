#!/usr/bin/env python3
"""Reproduce MP3(s) con el reproductor del kernel (`audio music`)."""
from __future__ import annotations

import argparse
import sys
from pathlib import Path

sys.path.append(str(Path(__file__).resolve().parent.parent.parent / "lib"))

from p4audio import AudioError, XinuAudio


def main(paths: list[str], volume: int = 80) -> int:
    audio = XinuAudio()
    try:
        statuses = audio.play_playlist(paths, volume=volume)
        for path, status in zip(paths, statuses):
            if status.state == "playing":
                print(
                    f"music: {path} -> reproduciendo "
                    f"({status.position_ms} / {status.duration_ms} ms, {status.volume} %)"
                )
            else:
                print(f"music: {path} -> {status.state}")
    except (AudioError, OSError) as exc:
        print(f"p4_audio_music: {exc}")
        return 1
    finally:
        try:
            audio.stop_music()
        finally:
            audio.close()
    return 0


if __name__ == "__main__":
    parser = argparse.ArgumentParser(
        description="Reproduce uno o varios MP3 con `audio music`.",
    )
    parser.add_argument("paths", nargs="+", help="rutas MP3 a reproducir (ej. /music/tema.mp3)")
    parser.add_argument("-v", "--volume", type=int, default=80, help="volumen 1..100 (def. 80)")
    args = parser.parse_args()
    raise SystemExit(main(args.paths, args.volume))
