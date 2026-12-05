#include "fsys.h"
#include <stdlib.h>
#include <string.h>

static void print_usage(const char *prog)
{
    fprintf(stderr,
            "Uso:\n"
            "  %s format -t <tamaño_MB> <disco.disc>\n"
            "  %s copy -rv <origen_real> <destino_virtual> <disco.disc>\n"
            "  %s copy -vr <origen_virtual> <salida_real> <disco.disc>\n"
            "  %s listar <disco.disc>\n"
            "  %s borrar <archivo_virtual> <disco.disc>\n",
            prog, prog, prog, prog, prog);
}

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        print_usage(argv[0]);
        return 1;
    }

    if (strcmp(argv[1], "format") == 0)
    {
        if (argc != 5 || strcmp(argv[2], "-t") != 0)
        {
            print_usage(argv[0]);
            return 1;
        }
        uint32_t size_mb = (uint32_t)atoi(argv[3]);
        return (fs_format(argv[4], size_mb) == 0) ? 0 : 1;
    }

    if (strcmp(argv[1], "copy") == 0)
    {
        if (argc != 6)
        {
            print_usage(argv[0]);
            return 1;
        }
        if (strcmp(argv[2], "-rv") == 0)
        {
            return (fs_copy_rv(argv[3], argv[4], argv[5]) == 0) ? 0 : 1;
        }
        if (strcmp(argv[2], "-vr") == 0)
        {
            return (fs_copy_vr(argv[3], argv[4], argv[5]) == 0) ? 0 : 1;
        }
        print_usage(argv[0]);
        return 1;
    }

    if (strcmp(argv[1], "listar") == 0)
    {
        if (argc != 3)
        {
            print_usage(argv[0]);
            return 1;
        }
        return (fs_list(argv[2]) == 0) ? 0 : 1;
    }

    if (strcmp(argv[1], "borrar") == 0)
    {
        if (argc != 4)
        {
            print_usage(argv[0]);
            return 1;
        }
        return (fs_delete(argv[2], argv[3]) == 0) ? 0 : 1;
    }

    print_usage(argv[0]);
    return 1;
}
