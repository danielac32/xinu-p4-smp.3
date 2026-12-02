#!/usr/bin/env python3
"""Reproducir un audio guardado (RAW/WAV) desde la SD."""
from __future__ import annotations

import argparse
import sys
from pathlib import Path

sys.path.append(str(Path(__file__).resolve().parent.parent.parent / "lib"))

from p4audio import AudioError, XinuAudio


def main(path: str = "/music/voice_0.raw") -> int:
    audio = XinuAudio()
    try:
        audio.play_wav(path, timeout=30.0)
    except (AudioError, OSError) as exc:
        print(f"p4_audio_playback_saved: {exc}")
        return 1
    finally:
        audio.close()
    return 0


if __name__ == "__main__":
    parser = argparse.ArgumentParser(
        description="Reproduce un audio guardado (RAW/WAV) con `audio play`.",
    )
    parser.add_argument("path", nargs="?", default="/music/voice_0.raw", help="ruta de audio guardado (ej. /music/voice_0.raw)")
    args = parser.parse_args()
    raise SystemExit(main(args.path))
