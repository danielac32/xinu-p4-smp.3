/**
 * @file jvm.h
 *
 * Device class del JVM portable.  El dispositivo no hace E/S: las natives
 * viven en device/jvm/ y el interpretador en jvm/.  El header solo existe
 * porque el generador de conf.c espera <jvm.h> para cada clase declarada.
 */
