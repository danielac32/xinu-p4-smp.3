/* cat - programa separado compilable con scc + start.S
 * Reimplementacion minima de shell/xsh_cat.c con int main(argc, argv). */

#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <kernel.h>
#include <fsutil.h>

int main(int argc, char **argv)
{
    int i;
    int rc = OK;

    if (argc < 2)
    {
        printf("usage: cat FILE...\n");
        return SYSERR;
    }
    if (!fs_mounted())
    {
        printf("cat: no FAT volume mounted\n");
        return SYSERR;
    }

    for (i = 1; i < argc; i++)
    {
        char path[FS_PATH_MAX];
        void *f;
        int c;

        if (!fs_resolve(argv[i], path, sizeof(path)))
        {
            printf("cat: path too long\n");
            rc = SYSERR;
            continue;
        }
        if (fl_is_dir(path))
        {
            printf("cat: %s: is a directory\n", path);
            rc = SYSERR;
            continue;
        }
        f = fl_fopen(path, "r");
        if (f == NULL)
        {
            printf("cat: %s: cannot open\n", path);
            rc = SYSERR;
            continue;
        }
        while ((c = fl_fgetc(f)) >= 0)
            putchar(c);
        fl_fclose(f);
    }
    return rc;
}
