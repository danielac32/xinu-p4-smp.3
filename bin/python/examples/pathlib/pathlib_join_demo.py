"""pathlib: join / joinpath, estilo estándar."""
from pathlib import Path

p = Path("/usr/share")
print(p / "python" / "examples")
print(p.joinpath("python", "examples"))
print(Path("a").joinpath("b", "c.txt"))
print(Path("/tmp").joinpath())
