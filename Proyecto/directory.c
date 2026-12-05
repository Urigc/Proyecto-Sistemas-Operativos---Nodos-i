#include "fsys.h"
#include <string.h>

int dir_init(FILE *fp, const Superblock *sb)
{
    DirectoryEntry entries[ENTRIES_PER_BLOCK];
    memset(entries, 0, sizeof(entries));

    for (uint32_t i = 0; i < ENTRIES_PER_BLOCK; i++)
    {
        entries[i].inode_num = INVALID_INODE;
    }

    for (uint32_t b = 0; b < sb->root_dir_blocks; b++)
    {
        if (write_block(fp, sb->root_dir_start + b, entries) != 0)
        {
            return -1;
        }
    }
    return 0;
}

int dir_find(FILE *fp, const Superblock *sb, const char *name, uint32_t *inode_num, uint32_t *entry_idx)
{
    DirectoryEntry entries[ENTRIES_PER_BLOCK];

    for (uint32_t b = 0; b < sb->root_dir_blocks; b++)
    {
        if (read_block(fp, sb->root_dir_start + b, entries) != 0)
            return -1;

        for (uint32_t i = 0; i < ENTRIES_PER_BLOCK; i++)
        {
            if (entries[i].inode_num != INVALID_INODE &&
                strncmp(entries[i].name, name, sizeof(entries[i].name)) == 0)
            {
                if (inode_num)
                    *inode_num = entries[i].inode_num;
                if (entry_idx)
                    *entry_idx = (b * ENTRIES_PER_BLOCK) + i;
                return 0;
            }
        }
    }
    return -1;
}

int dir_add(FILE *fp, const Superblock *sb, const char *name, uint32_t inode_num)
{
    DirectoryEntry entries[ENTRIES_PER_BLOCK];

    for (uint32_t b = 0; b < sb->root_dir_blocks; b++)
    {
        if (read_block(fp, sb->root_dir_start + b, entries) != 0)
            return -1;

        for (uint32_t i = 0; i < ENTRIES_PER_BLOCK; i++)
        {
            if (entries[i].inode_num == INVALID_INODE)
            {
                memset(&entries[i], 0, sizeof(DirectoryEntry));
                snprintf(entries[i].name, sizeof(entries[i].name), "%s", name);
                entries[i].inode_num = inode_num;
                return write_block(fp, sb->root_dir_start + b, entries);
            }
        }
    }
    return -1; /* Directorio lleno */
}

int dir_remove(FILE *fp, const Superblock *sb, const char *name)
{
    DirectoryEntry entries[ENTRIES_PER_BLOCK];

    for (uint32_t b = 0; b < sb->root_dir_blocks; b++)
    {
        if (read_block(fp, sb->root_dir_start + b, entries) != 0)
            return -1;

        for (uint32_t i = 0; i < ENTRIES_PER_BLOCK; i++)
        {
            if (entries[i].inode_num != INVALID_INODE &&
                strncmp(entries[i].name, name, sizeof(entries[i].name)) == 0)
            {
                memset(&entries[i], 0, sizeof(DirectoryEntry));
                entries[i].inode_num = INVALID_INODE;
                return write_block(fp, sb->root_dir_start + b, entries);
            }
        }
    }
    return -1;
}

static void format_permissions(uint16_t perm, char out[11])
{
    out[0] = '-';
    out[1] = (perm & 0400) ? 'r' : '-';
    out[2] = (perm & 0200) ? 'w' : '-';
    out[3] = (perm & 0100) ? 'x' : '-';
    out[4] = (perm & 0040) ? 'r' : '-';
    out[5] = (perm & 0020) ? 'w' : '-';
    out[6] = (perm & 0010) ? 'x' : '-';
    out[7] = (perm & 0004) ? 'r' : '-';
    out[8] = (perm & 0002) ? 'w' : '-';
    out[9] = (perm & 0001) ? 'x' : '-';
    out[10] = '\0';
}

int dir_list(FILE *fp, const Superblock *sb)
{
    DirectoryEntry entries[ENTRIES_PER_BLOCK];
    uint32_t count = 0;

    for (uint32_t b = 0; b < sb->root_dir_blocks; b++)
    {
        if (read_block(fp, sb->root_dir_start + b, entries) != 0)
            return -1;

        for (uint32_t i = 0; i < ENTRIES_PER_BLOCK; i++)
        {
            if (entries[i].inode_num != INVALID_INODE)
            {
                Inode inode;
                if (inode_read(fp, sb, entries[i].inode_num, &inode) == 0 && inode.used)
                {
                    char perms[11];
                    format_permissions(inode.permissions, perms);
                    uint32_t size_kb = (inode.size == 0) ? 0 : ((inode.size + 1023) / 1024);
                    printf("%s  %6u KB  %s\n", perms, size_kb, entries[i].name);
                    count++;
                }
            }
        }
    }

    if (count == 0)
    {
        printf("(El disco virtual está vacío)\n");
    }
    return 0;
}