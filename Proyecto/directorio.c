#include "vfs.h"
#include <string.h>

int dir_init(FILE *fp, const Superblock *sb)
{
    EntradaDirectorio entradas[ENTRIES_PER_BLOCK];
    memset(entradas, 0, sizeof(entradas));

    for (uint32_t i = 0; i < ENTRIES_PER_BLOCK; i++)
    {
        entradas[i].num_inodo = INVALID_INODE;
    }

    for (uint32_t b = 0; b < sb->root_dir_blocks; b++)
    {
        if (escribir_bloque(fp, sb->root_dir_start + b, entradas) != 0)
            return -1;
    }
    return 0;
}

int dir_buscar(FILE *fp, const Superblock *sb, const char *nombre, uint32_t *num_inodo_out)
{
    EntradaDirectorio entradas[ENTRIES_PER_BLOCK];

    for (uint32_t b = 0; b < sb->root_dir_blocks; b++)
    {
        if (leer_bloque(fp, sb->root_dir_start + b, entradas) != 0)
            return -1;

        for (uint32_t i = 0; i < ENTRIES_PER_BLOCK; i++)
        {
            if (entradas[i].num_inodo != INVALID_INODE &&
                strncmp(entradas[i].nombre, nombre, sizeof(entradas[i].nombre)) == 0)
            {
                if (num_inodo_out)
                    *num_inodo_out = entradas[i].num_inodo;
                return 0;
            }
        }
    }
    return -1;
}

int dir_agregar(FILE *fp, const Superblock *sb, const char *nombre, uint32_t num_inodo)
{
    EntradaDirectorio entradas[ENTRIES_PER_BLOCK];

    for (uint32_t b = 0; b < sb->root_dir_blocks; b++)
    {
        if (leer_bloque(fp, sb->root_dir_start + b, entradas) != 0)
            return -1;

        for (uint32_t i = 0; i < ENTRIES_PER_BLOCK; i++)
        {
            if (entradas[i].num_inodo == INVALID_INODE)
            {
                memset(&entradas[i], 0, sizeof(EntradaDirectorio));
                snprintf(entradas[i].nombre, sizeof(entradas[i].nombre), "%s", nombre);
                entradas[i].num_inodo = num_inodo;
                return escribir_bloque(fp, sb->root_dir_start + b, entradas);
            }
        }
    }
    return -1;
}

int dir_eliminar(FILE *fp, const Superblock *sb, const char *nombre)
{
    EntradaDirectorio entradas[ENTRIES_PER_BLOCK];

    for (uint32_t b = 0; b < sb->root_dir_blocks; b++)
    {
        if (leer_bloque(fp, sb->root_dir_start + b, entradas) != 0)
            return -1;

        for (uint32_t i = 0; i < ENTRIES_PER_BLOCK; i++)
        {
            if (entradas[i].num_inodo != INVALID_INODE &&
                strncmp(entradas[i].nombre, nombre, sizeof(entradas[i].nombre)) == 0)
            {
                memset(&entradas[i], 0, sizeof(EntradaDirectorio));
                entradas[i].num_inodo = INVALID_INODE;
                return escribir_bloque(fp, sb->root_dir_start + b, entradas);
            }
        }
    }
    return -1;
}

int dir_listar(FILE *fp, const Superblock *sb)
{
    EntradaDirectorio entradas[ENTRIES_PER_BLOCK];
    uint32_t archivos_activos = 0;

    printf("%-28s | %-6s | %-14s | %-15s | %-16s | %-19s\n",
           "Nombre", "Nodo-i", "Tamano (bytes)", "Bloques datos", "Bloques indices", "Fecha de creacion");
    printf("-----------------------------+--------+----------------+-----------------+------------------+---------------------\n");

    for (uint32_t b = 0; b < sb->root_dir_blocks; b++)
    {
        if (leer_bloque(fp, sb->root_dir_start + b, entradas) != 0)
            return -1;

        for (uint32_t i = 0; i < ENTRIES_PER_BLOCK; i++)
        {
            if (entradas[i].num_inodo != INVALID_INODE)
            {
                Inodo inodo;
                if (inodo_leer(fp, sb, entradas[i].num_inodo, &inodo) == 0 && inodo.ocupado)
                {
                    uint32_t blq_indices = inodo_calcular_bloques_indices(inodo.bloques_datos);
                    time_t t = (time_t)inodo.fecha_creacion;
                    struct tm *tm_info = localtime(&t);
                    char fecha_str[24] = "N/A";
                    if (tm_info)
                    {
                        strftime(fecha_str, sizeof(fecha_str), "%Y-%m-%d %H:%M:%S", tm_info);
                    }

                    printf("%-28s | %-6u | %-14u | %-15u | %-16u | %-19s\n",
                           entradas[i].nombre,
                           entradas[i].num_inodo,
                           inodo.tamano_bytes,
                           inodo.bloques_datos,
                           blq_indices,
                           fecha_str);
                    archivos_activos++;
                }
            }
        }
    }

    if (archivos_activos == 0)
    {
        printf("(Sin archivos almacenados en el sistema virtual)\n");
    }

    uint64_t bytes_disponibles = (uint64_t)sb->free_data_blocks * sb->block_size;
    double kb_disponibles = (double)bytes_disponibles / 1024.0;

    printf("-------------------------------------------------------------------------------------------------------------------\n");
    printf("Resumen del Sistema Virtual:\n");
    printf("  Nodos-i libres/totales : %u / %u\n", sb->free_inodes, sb->total_inodes);
    printf("  Bloques libres/totales : %u / %u (Area de Datos; Total disco: %u bloques)\n",
           sb->free_data_blocks, sb->total_data_blocks, sb->total_blocks);
    printf("  Espacio disponible     : %llu bytes (%.2f KB)\n",
           (unsigned long long)bytes_disponibles, kb_disponibles);

    return 0;
}