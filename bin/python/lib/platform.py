"""Minimal platform module for MicroPython on Xinu/ESP32-P4."""

import os
import sys

_UNAME = None


def uname():
    global _UNAME
    if _UNAME is None:
        try:
            u = os.uname()
        except Exception:
            u = ("Xinu", "xinu-p4", "2.0", "ESP32-P4", "riscv32")
        # os.uname() may be tuple or object
        try:
            sysname = u.sysname
            nodename = u.nodename
            release = u.release
            version = u.version
            machine = u.machine
        except Exception:
            sysname, nodename, release, version, machine = u[0], u[1], u[2], u[3], u[4]
        _UNAME = (sysname, nodename, release, version, machine)
    return _UNAME


def system():
    return uname()[0]


def node():
    return uname()[1]


def release():
    return uname()[2]


def version():
    return uname()[3]


def machine():
    return uname()[4]


def processor():
    return machine()


def platform(aliased=False, terse=False):
    u = uname()
    s = "%s-%s-%s-%s" % (u[0], u[2], u[3], u[4])
    if terse:
        return s
    return s


def python_implementation():
    return "MicroPython"


def python_version():
    v = getattr(sys, "version_info", (0, 0, 0))
    return "%s.%s.%s" % (v[0], v[1], v[2])


def libc_ver(executable=None, lib="", version="", chunksize=16384):
    return ("newlib", "")
