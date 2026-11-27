/* xsh_tinycc.c - Comando 'tinycc': invoca el compilador TinyVM */
/* Embedded Xinu, Copyright (C) 2026.  All rights reserved. */

#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <kernel.h>
#include <fsutil.h>

#ifndef DIR_BC
#define DIR_BC "/"
#endif

#define TINYCC_MAXARGS 32

extern int main_compiler(int argc, char **argv);

static void tinycc_usage(void)
{
    printf("Uso: tinycc <entrada.tvm> [-o salida.bc]\n");
    printf("  Si no se da -o, el .bc se guarda en el directorio actual\n");
    printf("  tinycc version        Muestra version\n");
    printf("  tinycc -v             Igual que 'version'\n");
}

/**
 * @ingroup shell
 *
 * Shell command (tinycc): compila un fichero .tvm a .bc con TinyVM.
 * Resuelve rutas relativas contra el CWD del shell (fs_cwd), igual que
 * 'ls', 'cat', etc.
 *
 * @param nargs number of arguments in args array (incluye args[0])
 * @param args  array of arguments
 * @return OK on success, SYSERR on error
 */
shellcmd xsh_tinycc(int nargs, char *args[])
{
    char *cargv[TINYCC_MAXARGS];
    char  inpath[FS_PATH_MAX];
    char  outpath[FS_PATH_MAX];
    char  dflt_out[FS_PATH_MAX];
    const char *base;
    const char *in_arg = NULL;
    const char *out_arg = NULL;
    int   i;
    int   cargc;
    int   rc;

    /* --- help / version ------------------------------------------------ */
    if (nargs == 2 &&
        (strcmp(args[1], "--help") == 0 || strcmp(args[1], "-h") == 0))
    {
        tinycc_usage();
        return OK;
    }

    if (nargs < 2)
    {
        tinycc_usage();
        return OK;
    }

    if (strcmp(args[1], "version") == 0 || strcmp(args[1], "-v") == 0)
    {
        /* Delegamos en el compilador, que ya sabe imprimir la version. */
        cargv[0] = "tinycc";
        cargv[1] = "version";
        cargv[2] = NULL;
        main_compiler(2, cargv);
        return OK;
    }

    /* --- parseo mínimo de argumentos ---------------------------------- */
    /* Aceptamos: tinycc <in.tvm> [-o <out.bc>]
     * El resto lo pasamos al compilador, pero resolvemos rutas. */
    for (i = 1; i < nargs; i++)
    {
        if (strcmp(args[i], "-o") == 0)
        {
            if (i + 1 >= nargs)
            {
                fprintf(stderr, "tinycc: falta el argumento de -o\n");
                return SYSERR;
            }
            out_arg = args[++i];
            continue;
        }

        if (args[i][0] == '-' && args[i][1] != '\0')
        {
            /* Opción desconocida: la dejamos pasar al compilador tal cual,
             * pero podrías rechazarla aquí. */
            continue;
        }

        if (in_arg == NULL)
        {
            in_arg = args[i];
        }
        else
        {
            /* Más de una entrada: se lo pasamos al compilador y que decida. */
            fprintf(stderr, "tinycc: solo se admite una entrada\n");
            return SYSERR;
        }
    }

    if (in_arg == NULL)
    {
        tinycc_usage();
        return SYSERR;
    }

    if (!fs_mounted())
    {
        fprintf(stderr, "tinycc: no FAT volume mounted\n");
        return SYSERR;
    }

    /* --- resolver la entrada ------------------------------------------ */
    if (!fs_resolve(in_arg, inpath, sizeof(inpath)))
    {
        fprintf(stderr, "tinycc: %s: path too long\n", in_arg);
        return SYSERR;
    }

    if (!fs_exists(inpath))
    {
        fprintf(stderr, "tinycc: %s: no such file\n", inpath);
        return SYSERR;
    }

    /* --- resolver la salida (o construir la por defecto) --------------- */
    if (out_arg != NULL)
    {
        if (!fs_resolve(out_arg, outpath, sizeof(outpath)))
        {
            fprintf(stderr, "tinycc: %s: path too long\n", out_arg);
            return SYSERR;
        }
    }
    else
    {
        /* Por defecto: mismo directorio que la entrada, <base>.bc.
         * Si el compilador espera que el fichero se llame tal cual y él
         * añade el prefijo DIR_BC, deja out_arg == NULL y no generes
         * outpath (mira la nota de abajo). */
        size_t dirlen;
        base = fs_basename(inpath);

        /* Copia el directorio de la entrada */
        strncpy(dflt_out, inpath, sizeof(dflt_out) - 1);
        dflt_out[sizeof(dflt_out) - 1] = '\0';
        {
            char *slash = strrchr(dflt_out, '/');
            if (slash != NULL) *slash = '\0';
            else               strcpy(dflt_out, "/");
        }
        dirlen = strlen(dflt_out);

        /* Construye <dir>/<base>.bc, recortando la extensión .tvm si la hay */
        {
            char stem[64];
            size_t sl = strlen(base);
            if (sl > 4 && strcmp(base + sl - 4, ".tvm") == 0)
                sl -= 4;
            if (sl >= sizeof(stem)) sl = sizeof(stem) - 1;
            memcpy(stem, base, sl);
            stem[sl] = '\0';

            if (dirlen + 1 + strlen(stem) + 3 + 1 >= sizeof(dflt_out))
            {
                fprintf(stderr, "tinycc: default output path too long\n");
                return SYSERR;
            }

            if (dirlen == 0 || dflt_out[dirlen - 1] != '/')
            {
                dflt_out[dirlen++] = '/';
            }
            dflt_out[dirlen] = '\0';
            strcat(dflt_out, stem);
            strcat(dflt_out, ".bc");
        }

        if (!fs_resolve(dflt_out, outpath, sizeof(outpath)))
        {
            fprintf(stderr, "tinycc: default output path too long\n");
            return SYSERR;
        }
    }

    /* --- construir el argv para main_compiler ------------------------- */
    /* argv[0] = "tinycc"
     * argv[1] = inpath   (ya resuelto contra fs_cwd)
     * argv[2] = "-o"
     * argv[3] = outpath  (ya resuelto)
     * argv[4] = NULL
     *
     * NOTA: si tu main_compiler ya construye él mismo la salida como
     * DIR_BC + basename y NO acepta -o, elimina argv[2]/argv[3] y ajusta
     * cargc a 2. */
    cargv[0] = "tinycc";
    cargv[1] = inpath;
    cargv[2] = "-o";
    cargv[3] = outpath;
    cargv[4] = NULL;
    cargc = 4;

    rc = main_compiler(cargc, cargv);
    return (rc == 0) ? OK : SYSERR;
}