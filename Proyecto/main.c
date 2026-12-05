#include "vfs.h"
#include <stdlib.h>
#include <string.h>

static void mostrar_uso(const char *prog)
{
    fprintf(stderr,
            "Uso:\n"
            "  %s formatear <archivo_disco> <tamano_MB> [-f]\n"
            "  %s copiar rv <archivo_disco> <archivo_origen> <archivo_destino>\n"
            "  %s copiar vr <archivo_disco> <archivo_origen> <archivo_destino>\n"
            "  %s borrar <archivo_disco> <nombre_archivo_virtual>\n"
            "  %s listar <archivo_disco>\n",
            prog, prog, prog, prog, prog);
}

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        mostrar_uso(argv[0]);
        return 1;
    }

    if (strcmp(argv[1], "formatear") == 0)
    {
        bool forzar = false;
        const char *ruta_disco = NULL;
        const char *tam_str = NULL;

        for (int i = 2; i < argc; i++)
        {
            if (strcmp(argv[i], "-f") == 0)
            {
                forzar = true;
            }
            else if (!ruta_disco)
            {
                ruta_disco = argv[i];
            }
            else if (!tam_str)
            {
                tam_str = argv[i];
            }
            else
            {
                mostrar_uso(argv[0]);
                return 1;
            }
        }

        if (!ruta_disco || !tam_str)
        {
            mostrar_uso(argv[0]);
            return 1;
        }
        uint32_t tamano_mb = (uint32_t)atoi(tam_str);
        return (vfs_formatear(ruta_disco, tamano_mb, forzar) == 0) ? 0 : 1;
    }

    if (strcmp(argv[1], "copiar") == 0)
    {
        if (argc != 6)
        {
            mostrar_uso(argv[0]);
            return 1;
        }
        if (strcmp(argv[2], "rv") == 0)
        {
            return (vfs_copiar_rv(argv[3], argv[4], argv[5]) == 0) ? 0 : 1;
        }
        if (strcmp(argv[2], "vr") == 0)
        {
            return (vfs_copiar_vr(argv[3], argv[4], argv[5]) == 0) ? 0 : 1;
        }
        mostrar_uso(argv[0]);
        return 1;
    }

    if (strcmp(argv[1], "borrar") == 0)
    {
        if (argc != 4)
        {
            mostrar_uso(argv[0]);
            return 1;
        }
        return (vfs_borrar(argv[2], argv[3]) == 0) ? 0 : 1;
    }

    if (strcmp(argv[1], "listar") == 0)
    {
        if (argc != 3)
        {
            mostrar_uso(argv[0]);
            return 1;
        }
        return (vfs_listar(argv[2]) == 0) ? 0 : 1;
    }

    mostrar_uso(argv[0]);
    return 1;
}