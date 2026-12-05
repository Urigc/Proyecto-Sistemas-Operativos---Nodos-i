#include "fsys.h"
#include <string.h>

int bitmap_init(FILE *fp, const Superblock *sb)
{
    uint8_t block[BLOCK_SIZE];
    uint32_t bit_idx = 0;

    for (uint32_t b = 0; b < sb->bitmap_blocks; b++)
    {
        memset(block, 0, BLOCK_SIZE);
        for (uint32_t byte = 0; byte < BLOCK_SIZE; byte++)
        {
            for (int bit = 0; bit < 8; bit++)
            {
                /* Marcar metadata inicial y bits fuera de total_blocks como ocupados (1) */
                if (bit_idx < sb->data_start || bit_idx >= sb->total_blocks)
                {
                    block[byte] |= (uint8_t)(1U << bit);
                }
                bit_idx++;
            }
        }
        if (write_block(fp, sb->bitmap_start + b, block) != 0)
        {
            return -1;
        }
    }
    return 0;
}

int bitmap_set(FILE *fp, const Superblock *sb, uint32_t block_num, bool used)
{
    if (block_num >= sb->total_blocks)
        return -1;

    uint32_t byte_offset = block_num / 8;
    uint8_t bit_mask = (uint8_t)(1U << (block_num % 8));
    uint32_t bm_block = sb->bitmap_start + (byte_offset / BLOCK_SIZE);
    uint32_t in_block = byte_offset % BLOCK_SIZE;

    uint8_t buffer[BLOCK_SIZE];
    if (read_block(fp, bm_block, buffer) != 0)
        return -1;

    if (used)
    {
        buffer[in_block] |= bit_mask;
    }
    else
    {
        buffer[in_block] &= (uint8_t)(~bit_mask);
    }

    return write_block(fp, bm_block, buffer);
}

int bitmap_get(FILE *fp, const Superblock *sb, uint32_t block_num)
{
    if (block_num >= sb->total_blocks)
        return -1;

    uint32_t byte_offset = block_num / 8;
    uint8_t bit_mask = (uint8_t)(1U << (block_num % 8));
    uint32_t bm_block = sb->bitmap_start + (byte_offset / BLOCK_SIZE);
    uint32_t in_block = byte_offset % BLOCK_SIZE;

    uint8_t buffer[BLOCK_SIZE];
    if (read_block(fp, bm_block, buffer) != 0)
        return -1;

    return (buffer[in_block] & bit_mask) ? 1 : 0;
}

uint32_t bitmap_count_free(FILE *fp, const Superblock *sb)
{
    uint8_t buffer[BLOCK_SIZE];
    uint32_t free_count = 0;
    uint32_t bit_idx = 0;

    for (uint32_t b = 0; b < sb->bitmap_blocks && bit_idx < sb->total_blocks; b++)
    {
        if (read_block(fp, sb->bitmap_start + b, buffer) != 0)
            return 0;

        for (uint32_t byte = 0; byte < BLOCK_SIZE && bit_idx < sb->total_blocks; byte++)
        {
            uint8_t val = buffer[byte];
            if (val == 0xFF)
            {
                bit_idx += 8;
                continue;
            }
            for (int bit = 0; bit < 8 && bit_idx < sb->total_blocks; bit++)
            {
                if ((val & (1U << bit)) == 0)
                {
                    free_count++;
                }
                bit_idx++;
            }
        }
    }
    return free_count;
}

uint32_t bitmap_alloc_block(FILE *fp, const Superblock *sb)
{
    uint8_t buffer[BLOCK_SIZE];
    uint32_t bit_idx = 0;

    for (uint32_t b = 0; b < sb->bitmap_blocks && bit_idx < sb->total_blocks; b++)
    {
        if (read_block(fp, sb->bitmap_start + b, buffer) != 0)
            return 0;

        /* Optimización por palabras de 32 bits */
        uint32_t *words = (uint32_t *)buffer;
        uint32_t num_words = BLOCK_SIZE / sizeof(uint32_t);

        for (uint32_t w = 0; w < num_words && bit_idx < sb->total_blocks; w++)
        {
            if (words[w] == 0xFFFFFFFFU)
            {
                bit_idx += 32;
                continue;
            }
            for (int bit = 0; bit < 32 && bit_idx < sb->total_blocks; bit++)
            {
                if ((words[w] & (1U << bit)) == 0)
                {
                    words[w] |= (1U << bit);
                    if (write_block(fp, sb->bitmap_start + b, buffer) != 0)
                    {
                        return 0;
                    }
                    /* Inicializar el bloque recién asignado en ceros */
                    uint8_t zero[BLOCK_SIZE] = {0};
                    write_block(fp, bit_idx, zero);
                    return bit_idx;
                }
                bit_idx++;
            }
        }
    }
    return 0; /* 0 = sin espacio (el bloque 0 es el superbloque) */
}