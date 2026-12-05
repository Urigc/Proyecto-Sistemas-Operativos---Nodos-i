#include "vfs.h"
#include <string.h>

int inodo_leer(FILE *fp, const Superblock *sb, uint32_t num_inodo, Inodo *inodo)
{
    if (num_inodo >= sb->total_inodes)
        return -1;

    uint32_t bloque_rel = num_inodo / INODES_PER_BLOCK;
    uint32_t idx_en_blq = num_inodo % INODES_PER_BLOCK;
    uint8_t buffer[BLOCK_SIZE];

    if (leer_bloque(fp, sb->inode_table_start + bloque_rel, buffer) != 0)
        return -1;

    memcpy(inodo, buffer + (idx_en_blq * sizeof(Inodo)), sizeof(Inodo));
    return 0;
}

int inodo_escribir(FILE *fp, const Superblock *sb, uint32_t num_inodo, const Inodo *inodo)
{
    if (num_inodo >= sb->total_inodes)
        return -1;

    uint32_t bloque_rel = num_inodo / INODES_PER_BLOCK;
    uint32_t idx_en_blq = num_inodo % INODES_PER_BLOCK;
    uint8_t buffer[BLOCK_SIZE];

    if (leer_bloque(fp, sb->inode_table_start + bloque_rel, buffer) != 0)
        return -1;

    memcpy(buffer + (idx_en_blq * sizeof(Inodo)), inodo, sizeof(Inodo));
    return escribir_bloque(fp, sb->inode_table_start + bloque_rel, buffer);
}

uint32_t inodo_calcular_bloques_indices(uint32_t bloques_datos)
{
    uint32_t indices = 0;
    if (bloques_datos > DIRECT_POINTERS)
    {
        indices += 1; /* Bloque indirecto simple */
    }
    if (bloques_datos > DIRECT_POINTERS + PTRS_PER_BLOCK)
    {
        uint32_t restantes = bloques_datos - (DIRECT_POINTERS + PTRS_PER_BLOCK);
        uint32_t bloques_l2 = (restantes + PTRS_PER_BLOCK - 1) / PTRS_PER_BLOCK;
        indices += 1 + bloques_l2; /* 1 bloque L1 + N bloques L2 */
    }
    return indices;
}

int inodo_obtener_o_asignar_bloque(FILE *fp, Superblock *sb, Inodo *inodo,
                                   uint32_t idx_logico, bool asignar, uint32_t *bloque_fisico)
{
    if (idx_logico >= MAX_FILE_BLOCKS)
        return -1;

    /* Nivel 1: 10 Apuntadores Directos (0 .. 9) */
    if (idx_logico < DIRECT_POINTERS)
    {
        if (inodo->directos[idx_logico] == 0)
        {
            if (!asignar)
                return -1;
            uint32_t nuevo = bitmap_datos_reservar_bloque(fp, sb);
            if (nuevo == 0)
                return -1;
            inodo->directos[idx_logico] = nuevo;
        }
        *bloque_fisico = inodo->directos[idx_logico];
        return 0;
    }

    /* Nivel 2: Apuntador Indirecto Simple (10 .. 265) */
    if (idx_logico < DIRECT_POINTERS + PTRS_PER_BLOCK)
    {
        uint32_t idx_simple = idx_logico - DIRECT_POINTERS;

        if (inodo->indirecto_simple == 0)
        {
            if (!asignar)
                return -1;
            uint32_t blq_idx = bitmap_datos_reservar_bloque(fp, sb);
            if (blq_idx == 0)
                return -1;
            inodo->indirecto_simple = blq_idx;
        }

        uint32_t apuntadores[PTRS_PER_BLOCK];
        if (leer_bloque(fp, inodo->indirecto_simple, apuntadores) != 0)
            return -1;

        if (apuntadores[idx_simple] == 0)
        {
            if (!asignar)
                return -1;
            uint32_t nuevo = bitmap_datos_reservar_bloque(fp, sb);
            if (nuevo == 0)
                return -1;
            apuntadores[idx_simple] = nuevo;
            if (escribir_bloque(fp, inodo->indirecto_simple, apuntadores) != 0)
                return -1;
        }

        *bloque_fisico = apuntadores[idx_simple];
        return 0;
    }

    /* Nivel 3: Apuntador Indirecto Doble (266 .. 65801) */
    uint32_t desp = idx_logico - (DIRECT_POINTERS + PTRS_PER_BLOCK);
    uint32_t idx_l1 = desp / PTRS_PER_BLOCK;
    uint32_t idx_l2 = desp % PTRS_PER_BLOCK;

    if (inodo->indirecto_doble == 0)
    {
        if (!asignar)
            return -1;
        uint32_t blq_l1 = bitmap_datos_reservar_bloque(fp, sb);
        if (blq_l1 == 0)
            return -1;
        inodo->indirecto_doble = blq_l1;
    }

    uint32_t ptrs_l1[PTRS_PER_BLOCK];
    if (leer_bloque(fp, inodo->indirecto_doble, ptrs_l1) != 0)
        return -1;

    if (ptrs_l1[idx_l1] == 0)
    {
        if (!asignar)
            return -1;
        uint32_t blq_l2 = bitmap_datos_reservar_bloque(fp, sb);
        if (blq_l2 == 0)
            return -1;
        ptrs_l1[idx_l1] = blq_l2;
        if (escribir_bloque(fp, inodo->indirecto_doble, ptrs_l1) != 0)
            return -1;
    }

    uint32_t ptrs_l2[PTRS_PER_BLOCK];
    if (leer_bloque(fp, ptrs_l1[idx_l1], ptrs_l2) != 0)
        return -1;

    if (ptrs_l2[idx_l2] == 0)
    {
        if (!asignar)
            return -1;
        uint32_t nuevo = bitmap_datos_reservar_bloque(fp, sb);
        if (nuevo == 0)
            return -1;
        ptrs_l2[idx_l2] = nuevo;
        if (escribir_bloque(fp, ptrs_l1[idx_l1], ptrs_l2) != 0)
            return -1;
    }

    *bloque_fisico = ptrs_l2[idx_l2];
    return 0;
}

int inodo_liberar_todo(FILE *fp, Superblock *sb, uint32_t num_inodo)
{
    Inodo inodo;
    if (inodo_leer(fp, sb, num_inodo, &inodo) != 0)
        return -1;
    if (!inodo.ocupado)
        return -1;

    /* 1. Liberar apuntadores directos [0..9] */
    for (uint32_t i = 0; i < DIRECT_POINTERS; i++)
    {
        if (inodo.directos[i] != 0)
        {
            if (bitmap_datos_set(fp, sb, inodo.directos[i], false) == 0)
            {
                sb->free_data_blocks++;
            }
        }
    }

    /* 2. Liberar datos y bloque del indirecto simple */
    if (inodo.indirecto_simple != 0)
    {
        uint32_t ptrs[PTRS_PER_BLOCK];
        if (leer_bloque(fp, inodo.indirecto_simple, ptrs) == 0)
        {
            for (uint32_t i = 0; i < PTRS_PER_BLOCK; i++)
            {
                if (ptrs[i] != 0)
                {
                    if (bitmap_datos_set(fp, sb, ptrs[i], false) == 0)
                    {
                        sb->free_data_blocks++;
                    }
                }
            }
        }
        if (bitmap_datos_set(fp, sb, inodo.indirecto_simple, false) == 0)
        {
            sb->free_data_blocks++;
        }
    }

    /* 3. Liberar datos, bloques L2 y bloque L1 del indirecto doble */
    if (inodo.indirecto_doble != 0)
    {
        uint32_t ptrs_l1[PTRS_PER_BLOCK];
        if (leer_bloque(fp, inodo.indirecto_doble, ptrs_l1) == 0)
        {
            for (uint32_t i = 0; i < PTRS_PER_BLOCK; i++)
            {
                if (ptrs_l1[i] != 0)
                {
                    uint32_t ptrs_l2[PTRS_PER_BLOCK];
                    if (leer_bloque(fp, ptrs_l1[i], ptrs_l2) == 0)
                    {
                        for (uint32_t j = 0; j < PTRS_PER_BLOCK; j++)
                        {
                            if (ptrs_l2[j] != 0)
                            {
                                if (bitmap_datos_set(fp, sb, ptrs_l2[j], false) == 0)
                                {
                                    sb->free_data_blocks++;
                                }
                            }
                        }
                    }
                    if (bitmap_datos_set(fp, sb, ptrs_l1[i], false) == 0)
                    {
                        sb->free_data_blocks++;
                    }
                }
            }
        }
        if (bitmap_datos_set(fp, sb, inodo.indirecto_doble, false) == 0)
        {
            sb->free_data_blocks++;
        }
    }

    /* 4. Liberar nodo-i en su bitmap y limpiar su estructura en tabla */
    if (bitmap_inodos_set(fp, sb, num_inodo, false) == 0)
    {
        sb->free_inodes++;
    }
    memset(&inodo, 0, sizeof(Inodo));
    return inodo_escribir(fp, sb, num_inodo, &inodo);
}
