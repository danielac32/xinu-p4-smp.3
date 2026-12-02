"""Ejemplo de pathlib: rutas portables sin os.path manual."""

from pathlib import Path

base = Path("/apps/bin/python")
print("PATH base=", base)
print("PATH name=", base.name, "stem=", base.stem, "suffix=", base.suffix)

p = base / "path_demo.txt"
print("PATH p=", p)

p.write_text("hola pathlib\n")
print("PATH exists=", p.exists(), "is_file=", p.is_file(), "is_dir=", p.is_dir())
print("PATH read=", repr(p.read_text()))
print("PATH size=", p.stat()[6])

d = base / "path_demo_dir"
d.mkdir(exist_ok=True)
print("PATH dir exists=", d.is_dir())

child = d / "child.txt"
child.write_text("child\n")
print("PATH child=", child, "exists=", child.exists())
print("PATH iterdir=", [str(x.name) for x in d.iterdir()])

child.unlink()
d.rmdir()
p.unlink()
print("PATH cleaned")
print("PATH fin")
