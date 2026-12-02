"""Minimal pathlib.Path for MicroPython on Xinu.

Cubre el patron pedido: Path.home() / "..." / "...", exists(), name, stem,
suffix, read_text(), write_text(), is_file(), is_dir(), stat(), mkdir(),
unlink(), rmdir(), iterdir(), glob() simple y open().
"""

import os

_SEP = "/"


def _norm(parts):
    # parts: list of path components, already split
    stack = []
    absolute = False
    if parts and parts[0] == "":
        absolute = True
    for p in parts:
        if not p or p == ".":
            continue
        if p == "..":
            if stack and stack[-1] != "..":
                stack.pop()
            elif not absolute:
                stack.append(p)
            continue
        stack.append(p)
    s = _SEP.join(stack)
    if absolute:
        s = _SEP + s
    return s or "."


def _split(path):
    if not path:
        return []
    # Normalize backslashes not expected here, but be tolerant.
    path = path.replace("\\", _SEP)
    return path.split(_SEP)


def _join(base, *parts):
    segs = _split(base)
    for p in parts:
        if not p:
            continue
        p = str(p)
        if p.startswith(_SEP):
            segs = _split(p)
        else:
            segs.extend(_split(p))
    return _norm(segs)


class Path:
    def __init__(self, *args):
        if not args:
            self._p = "."
        else:
            segs = []
            for a in args:
                if isinstance(a, Path):
                    a = a._p
                else:
                    a = str(a)
                if not a:
                    continue
                if a.startswith(_SEP):
                    segs = _split(a)
                else:
                    segs.extend(_split(a))
            self._p = _norm(segs) if segs else "."

    @classmethod
    def home(cls):
        # Xinu no tiene usuarios; usar el cwd como "home" razonable.
        try:
            return cls(os.getcwd())
        except Exception:
            return cls("/")

    @classmethod
    def cwd(cls):
        return cls(os.getcwd())

    def __str__(self):
        return self._p

    def __repr__(self):
        return "Path('%s')" % self._p

    def __fspath__(self):
        return self._p

    def __truediv__(self, other):
        return Path(_join(self._p, str(other)))

    def __rtruediv__(self, other):
        return Path(_join(str(other), self._p))

    def joinpath(self, *pathsegments):
        return Path(_join(self._p, *(str(p) for p in pathsegments)))

    def __eq__(self, other):
        if isinstance(other, Path):
            return self._p == other._p
        return str(other) == self._p

    def __hash__(self):
        return hash(self._p)

    @property
    def name(self):
        p = self._p.rstrip(_SEP)
        if not p or p == _SEP:
            return ""
        i = p.rfind(_SEP)
        return p[i+1:] if i >= 0 else p

    @property
    def stem(self):
        n = self.name
        if n.startswith(".") and n.count(".") == 1:
            return n
        i = n.rfind(".")
        return n[:i] if i > 0 else n

    @property
    def suffix(self):
        n = self.name
        if n.startswith(".") and n.count(".") == 1:
            return ""
        i = n.rfind(".")
        return n[i:] if i > 0 else ""

    @property
    def parent(self):
        p = self._p.rstrip(_SEP)
        if p == "" or p == _SEP:
            return Path(self._p)
        i = p.rfind(_SEP)
        if i < 0:
            return Path(".")
        if i == 0:
            return Path(_SEP)
        return Path(p[:i])

    @property
    def parts(self):
        p = self._p
        if p == _SEP:
            return (_SEP,)
        if p.startswith(_SEP):
            rest = p[1:].split(_SEP)
            return (_SEP,) + tuple(x for x in rest if x)
        return tuple(x for x in p.split(_SEP) if x)

    def exists(self):
        try:
            os.stat(self._p)
            return True
        except:
            return False

    def is_file(self):
        try:
            return (os.stat(self._p)[0] & 0x8000) != 0
        except:
            return False

    def is_dir(self):
        try:
            return (os.stat(self._p)[0] & 0x4000) != 0
        except:
            return False

    def stat(self):
        return os.stat(self._p)

    def open(self, mode="r", *args):
        return open(self._p, mode, *args)

    def read_text(self):
        with open(self._p, "r") as f:
            return f.read()

    def write_text(self, data):
        with open(self._p, "w") as f:
            return f.write(data)

    def read_bytes(self):
        with open(self._p, "rb") as f:
            return f.read()

    def write_bytes(self, data):
        with open(self._p, "wb") as f:
            return f.write(data)

    def mkdir(self, parents=False, exist_ok=False):
        if self.exists():
            if exist_ok and self.is_dir():
                return
            raise OSError(17, "EEXIST", self._p)
        if parents:
            parent = self.parent
            if str(parent) != self._p and not parent.exists():
                parent.mkdir(parents=True, exist_ok=True)
        os.mkdir(self._p)

    def unlink(self):
        os.remove(self._p)

    def rmdir(self):
        os.rmdir(self._p)

    def rename(self, target):
        target = Path(target)
        os.rename(self._p, str(target))
        return target

    def iterdir(self):
        for name in os.listdir(self._p):
            yield Path(_join(self._p, name))

    def glob(self, pattern):
        # Solo patron simple: "*.ext" o nombre exacto en este directorio.
        if "/" in pattern:
            raise NotImplementedError("glob anidado no implementado")
        if pattern == "*":
            for n in os.listdir(self._p):
                yield Path(_join(self._p, n))
            return
        if pattern.startswith("*."):
            ext = pattern[1:]  # ".ext"
            for n in os.listdir(self._p):
                if n.endswith(ext):
                    yield Path(_join(self._p, n))
            return
        for n in os.listdir(self._p):
            if n == pattern:
                yield Path(_join(self._p, n))

    def resolve(self):
        # Sin symlinks en FAT; normalizar y hacer absoluto.
        p = self._p
        if not p.startswith(_SEP):
            p = _join(os.getcwd(), p)
        return Path(p)
