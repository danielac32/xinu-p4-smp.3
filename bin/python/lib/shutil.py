"""Minimal shutil module for MicroPython on Xinu."""

import os


def copyfileobj(fsrc, fdst, length=512):
    while True:
        buf = fsrc.read(length)
        if not buf:
            break
        fdst.write(buf)


def copyfile(src, dst):
    with open(src, "rb") as fsrc:
        with open(dst, "wb") as fdst:
            copyfileobj(fsrc, fdst)
    return dst


def copy(src, dst):
    try:
        st = os.stat(dst)
        if (st[0] & 0x4000) != 0:
            base = src
            i = base.rfind("/")
            if i >= 0:
                base = base[i + 1:]
            if dst == "/":
                dst = "/" + base
            else:
                dst = dst.rstrip("/") + "/" + base
    except Exception:
        pass
    return copyfile(src, dst)


def rmtree(path):
    try:
        st = os.stat(path)
    except Exception:
        raise
    if (st[0] & 0x4000) == 0:
        os.remove(path)
        return
    for name in os.listdir(path):
        child = path.rstrip("/") + "/" + name
        rmtree(child)
    os.rmdir(path)


def move(src, dst):
    try:
        st = os.stat(dst)
        if (st[0] & 0x4000) != 0:
            base = src
            i = base.rfind("/")
            if i >= 0:
                base = base[i + 1:]
            dst = dst.rstrip("/") + "/" + base
    except Exception:
        pass
    try:
        os.rename(src, dst)
        return dst
    except Exception:
        copy(src, dst)
        try:
            st = os.stat(src)
            if (st[0] & 0x4000) != 0:
                rmtree(src)
            else:
                os.remove(src)
        except Exception:
            pass
        return dst
