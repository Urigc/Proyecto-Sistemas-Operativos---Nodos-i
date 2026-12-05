#include "vfs.h"
#include <string.h>

/* ==================== BITMAP DE NODOS-I (Región 2: Bloque 1) ==================== */

int bitmap_inodos_init(FILE *fp, const Superblock *sb)
{
    uint8_t bloque[BLOCK_SIZE];
    memset(bloque, 0, BLOCK_SIZE);

    /* Marcar bits >= total_inodes como ocupados (1) para evitar asignaciones fuera de rango */
    for (uint32_t idx = sb->total_inodes; idx < BLOCK_SIZE * 8; idx++)
    {
        bloque[idx / 8] |= (uint8_t)(1U << (idx % 8));
    }

    return escribir_bloque(fp, sb->inode_bitmap_start, bloque);
}

int bitmap_inodos_set(FILE *fp, const Superblock *sb, uint32_t num_inodo, bool ocupado)
{
    if (num_inodo >= sb->total_inodes)
        return -1;

    uint8_t bloque[BLOCK_SIZE];
    if (leer_bloque(fp, sb->inode_bitmap_start, bloque) != 0)
        return -1;

    uint32_t byte = num_inodo / 8;
    uint8_t mask = (uint8_t)(1U << (num_inodo % 8));

    if (ocupado)
    {
        bloque[byte] |= mask;
    }
    else
    {
        bloque[byte] &= (uint8_t)(~mask);
    }

    return escribir_bloque(fp, sb->inode_bitmap_start, bloque);
}

int bitmap_inodos_reservar(FILE *fp, Superblock *sb, uint32_t *num_inodo_out)
{
    if (sb->free_inodes == 0)
        return -1;

    uint8_t bloque[BLOCK_SIZE];
    if (leer_bloque(fp, sb->inode_bitmap_start, bloque) != 0)
        return -1;

    for (uint32_t i = 0; i < sb->total_inodes; i++)
    {
        uint32_t byte = i / 8;
        uint8_t mask = (uint8_t)(1U << (i % 8));
        if ((bloque[byte] & mask) == 0)
        {
            bloque[byte] |= mask;
            if (escribir_bloque(fp, sb->inode_bitmap_start, bloque) != 0)
                return -1;
            sb->free_inodes--;
            *num_inodo_out = i;
            return 0;
        }
    }
    return -1;
}

/* ==================== BITMAP DE DATOS (Región 3: Bloques 2..k) ==================== */

int bitmap_datos_init(FILE *fp, const Superblock *sb)
{
    uint8_t bloque[BLOCK_SIZE];
    uint32_t bit_global = 0;

    for (uint32_t b = 0; b < sb->data_bitmap_blocks; b++)
    {
        memset(bloque, 0, BLOCK_SIZE);
        for (uint32_t byte = 0; byte < BLOCK_SIZE; byte++)
        {
            for (int bit = 0; bit < 8; bit++)
            {
                if (bit_global >= sb->total_data_blocks)
                {
                    bloque[byte] |= (uint8_t)(1U << bit);
                }
                bit_global++;
            }
        }
        if (escribir_bloque(fp, sb->data_bitmap_start + b, bloque) != 0)
            return -1;
    }
    return 0;
}

int bitmap_datos_set(FILE *fp, const Superblock *sb, uint32_t bloque_fisico, bool ocupado)
{
    if (bloque_fisico < sb->data_area_start || bloque_fisico >= sb->total_blocks)
    {
        return -1;
    }

    uint32_t idx_dato = bloque_fisico - sb->data_area_start;
    uint32_t byte_total = idx_dato / 8;
    uint8_t mask = (uint8_t)(1U << (idx_dato % 8));
    uint32_t bm_bloque = sb->data_bitmap_start + (byte_total / BLOCK_SIZE);
    uint32_t bm_offset = byte_total % BLOCK_SIZE;

    uint8_t buffer[BLOCK_SIZE];
    if (leer_bloque(fp, bm_bloque, buffer) != 0)
        return -1;

    if (ocupado)
    {
        buffer[bm_offset] |= mask;
    }
    else
    {
        buffer[bm_offset] &= (uint8_t)(~mask);
    }

    return escribir_bloque(fp, bm_bloque, buffer);
}

uint32_t bitmap_datos_reservar_bloque(FILE *fp, Superblock *sb)
{
    if (sb->free_data_blocks == 0)
        return 0;

    uint8_t buffer[BLOCK_SIZE];
    uint32_t idx_dato = 0;

    for (uint32_t b = 0; b < sb->data_bitmap_blocks && idx_dato < sb->total_data_blocks; b++)
    {
        if (leer_bloque(fp, sb->data_bitmap_start + b, buffer) != 0)
            return 0;

        uint32_t *palabras = (uint32_t *)buffer;
        uint32_t num_palabras = BLOCK_SIZE / sizeof(uint32_t);

        for (uint32_t w = 0; w < num_palabras && idx_dato < sb->total_data_blocks; w++)
        {
            if (palabras[w] == 0xFFFFFFFFU)
            {
                idx_dato += 32;
                continue;
            }
            for (int bit = 0; bit < 32 && idx_dato < sb->total_data_blocks; bit++)
            {
                if ((palabras[w] & (1U << bit)) == 0)
                {
                    palabras[w] |= (1U << bit);
                    if (escribir_bloque(fp, sb->data_bitmap_start + b, buffer) != 0)
                    {
                        return 0;
                    }
                    uint32_t bloque_fisico = sb->data_area_start + idx_dato;
                    uint8_t ceros[BLOCK_SIZE] = {0};
                    if (escribir_bloque(fp, bloque_fisico, ceros) != 0)
                    {
                        return 0;
                    }
                    sb->free_data_blocks--;
                    return bloque_fisico;
                }
                idx_dato++;
            }
        }
    }
    return 0; /* 0 es el Superbloque, nunca pertenece al área de datos */
}