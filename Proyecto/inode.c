#include "fsys.h"
#include <string.h>

int inode_read(FILE *fp, const Superblock *sb, uint32_t inode_num, Inode *inode)
{
    if (inode_num >= MAX_INODES)
        return -1;

    uint32_t block_offset = inode_num / INODES_PER_BLOCK;
    uint32_t index_in_blk = inode_num % INODES_PER_BLOCK;
    uint8_t buffer[BLOCK_SIZE];

    if (read_block(fp, sb->inode_table_start + block_offset, buffer) != 0)
    {
        return -1;
    }

    memcpy(inode, buffer + (index_in_blk * sizeof(Inode)), sizeof(Inode));
    return 0;
}

int inode_write(FILE *fp, const Superblock *sb, uint32_t inode_num, const Inode *inode)
{
    if (inode_num >= MAX_INODES)
        return -1;

    uint32_t block_offset = inode_num / INODES_PER_BLOCK;
    uint32_t index_in_blk = inode_num % INODES_PER_BLOCK;
    uint8_t buffer[BLOCK_SIZE];

    if (read_block(fp, sb->inode_table_start + block_offset, buffer) != 0)
    {
        return -1;
    }

    memcpy(buffer + (index_in_blk * sizeof(Inode)), inode, sizeof(Inode));
    return write_block(fp, sb->inode_table_start + block_offset, buffer);
}

uint32_t inode_alloc(FILE *fp, const Superblock *sb)
{
    Inode tmp;
    for (uint32_t i = 0; i < MAX_INODES; i++)
    {
        if (inode_read(fp, sb, i, &tmp) == 0 && tmp.used == 0)
        {
            return i;
        }
    }
    return INVALID_INODE;
}

int inode_get_or_alloc_block(FILE *fp, const Superblock *sb, Inode *inode,
                             uint32_t logical_idx, bool allocate, uint32_t *phys_block)
{
    if (logical_idx >= MAX_FILE_BLOCKS)
        return -1;

    /* 1. Punteros directos (0 .. 9) */
    if (logical_idx < DIRECT_POINTERS)
    {
        if (inode->direct[logical_idx] == 0)
        {
            if (!allocate)
                return -1;
            uint32_t new_blk = bitmap_alloc_block(fp, sb);
            if (new_blk == 0)
                return -1;
            inode->direct[logical_idx] = new_blk;
        }
        *phys_block = inode->direct[logical_idx];
        return 0;
    }

    /* 2. Puntero indirecto simple (10 .. 265) */
    if (logical_idx < DIRECT_POINTERS + PTRS_PER_BLOCK)
    {
        uint32_t s_idx = logical_idx - DIRECT_POINTERS;

        if (inode->single_indirect == 0)
        {
            if (!allocate)
                return -1;
            uint32_t ind_blk = bitmap_alloc_block(fp, sb);
            if (ind_blk == 0)
                return -1;
            inode->single_indirect = ind_blk;
        }

        uint32_t ptrs[PTRS_PER_BLOCK];
        if (read_block(fp, inode->single_indirect, ptrs) != 0)
            return -1;

        if (ptrs[s_idx] == 0)
        {
            if (!allocate)
                return -1;
            uint32_t data_blk = bitmap_alloc_block(fp, sb);
            if (data_blk == 0)
                return -1;
            ptrs[s_idx] = data_blk;
            if (write_block(fp, inode->single_indirect, ptrs) != 0)
                return -1;
        }

        *phys_block = ptrs[s_idx];
        return 0;
    }

    /* 3. Puntero indirecto doble (266 .. 65801) */
    uint32_t rem = logical_idx - (DIRECT_POINTERS + PTRS_PER_BLOCK);
    uint32_t l1_idx = rem / PTRS_PER_BLOCK;
    uint32_t l2_idx = rem % PTRS_PER_BLOCK;

    if (inode->double_indirect == 0)
    {
        if (!allocate)
            return -1;
        uint32_t dbl_blk = bitmap_alloc_block(fp, sb);
        if (dbl_blk == 0)
            return -1;
        inode->double_indirect = dbl_blk;
    }

    uint32_t l1_ptrs[PTRS_PER_BLOCK];
    if (read_block(fp, inode->double_indirect, l1_ptrs) != 0)
        return -1;

    if (l1_ptrs[l1_idx] == 0)
    {
        if (!allocate)
            return -1;
        uint32_t l2_blk = bitmap_alloc_block(fp, sb);
        if (l2_blk == 0)
            return -1;
        l1_ptrs[l1_idx] = l2_blk;
        if (write_block(fp, inode->double_indirect, l1_ptrs) != 0)
            return -1;
    }

    uint32_t l2_ptrs[PTRS_PER_BLOCK];
    if (read_block(fp, l1_ptrs[l1_idx], l2_ptrs) != 0)
        return -1;

    if (l2_ptrs[l2_idx] == 0)
    {
        if (!allocate)
            return -1;
        uint32_t data_blk = bitmap_alloc_block(fp, sb);
        if (data_blk == 0)
            return -1;
        l2_ptrs[l2_idx] = data_blk;
        if (write_block(fp, l1_ptrs[l1_idx], l2_ptrs) != 0)
            return -1;
    }

    *phys_block = l2_ptrs[l2_idx];
    return 0;
}

int inode_free_all(FILE *fp, const Superblock *sb, uint32_t inode_num)
{
    Inode inode;
    if (inode_read(fp, sb, inode_num, &inode) != 0)
        return -1;
    if (!inode.used)
        return -1;

    /* Liberar directos */
    for (uint32_t i = 0; i < DIRECT_POINTERS; i++)
    {
        if (inode.direct[i] != 0)
        {
            bitmap_set(fp, sb, inode.direct[i], false);
        }
    }

    /* Liberar indirecto simple */
    if (inode.single_indirect != 0)
    {
        uint32_t ptrs[PTRS_PER_BLOCK];
        if (read_block(fp, inode.single_indirect, ptrs) == 0)
        {
            for (uint32_t i = 0; i < PTRS_PER_BLOCK; i++)
            {
                if (ptrs[i] != 0)
                {
                    bitmap_set(fp, sb, ptrs[i], false);
                }
            }
        }
        bitmap_set(fp, sb, inode.single_indirect, false);
    }

    /* Liberar indirecto doble */
    if (inode.double_indirect != 0)
    {
        uint32_t l1_ptrs[PTRS_PER_BLOCK];
        if (read_block(fp, inode.double_indirect, l1_ptrs) == 0)
        {
            for (uint32_t i = 0; i < PTRS_PER_BLOCK; i++)
            {
                if (l1_ptrs[i] != 0)
                {
                    uint32_t l2_ptrs[PTRS_PER_BLOCK];
                    if (read_block(fp, l1_ptrs[i], l2_ptrs) == 0)
                    {
                        for (uint32_t j = 0; j < PTRS_PER_BLOCK; j++)
                        {
                            if (l2_ptrs[j] != 0)
                            {
                                bitmap_set(fp, sb, l2_ptrs[j], false);
                            }
                        }
                    }
                    bitmap_set(fp, sb, l1_ptrs[i], false);
                }
            }
        }
        bitmap_set(fp, sb, inode.double_indirect, false);
    }

    memset(&inode, 0, sizeof(Inode));
    return inode_write(fp, sb, inode_num, &inode);
}
