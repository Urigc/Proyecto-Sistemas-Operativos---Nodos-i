#ifndef FSYS_H
#define FSYS_H

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <time.h>

#define BLOCK_SIZE 1024
#define MAGIC_NUMBER 0x46535953 /* "FSYS" */
#define INVALID_INODE 0xFFFFFFFF

#define INODE_TABLE_START 1
#define INODE_TABLE_BLOCKS 10 /* 40 i-nodos en total (4 por bloque) */
#define INODES_PER_BLOCK (BLOCK_SIZE / sizeof(Inode))
#define MAX_INODES (INODE_TABLE_BLOCKS * INODES_PER_BLOCK)

#define BITMAP_START 11
#define ROOT_DIR_BLOCKS 10 /* 40 entradas de 256 bytes */
#define ENTRIES_PER_BLOCK (BLOCK_SIZE / sizeof(DirectoryEntry))
#define MAX_DIR_ENTRIES (ROOT_DIR_BLOCKS * ENTRIES_PER_BLOCK)

#define DIRECT_POINTERS 10
#define PTRS_PER_BLOCK (BLOCK_SIZE / sizeof(uint32_t)) /* 256 punteros */
#define MAX_FILE_BLOCKS (DIRECT_POINTERS + PTRS_PER_BLOCK + (PTRS_PER_BLOCK * PTRS_PER_BLOCK))
#define MAX_FILE_SIZE ((uint64_t)MAX_FILE_BLOCKS * BLOCK_SIZE)

#pragma pack(push, 1)

typedef struct
{
    uint32_t magic;
    uint64_t disk_size;
    uint32_t block_size;
    uint32_t total_blocks;
    uint32_t inode_table_start;
    uint32_t inode_table_blocks;
    uint32_t bitmap_start;
    uint32_t bitmap_blocks;
    uint32_t root_dir_start;
    uint32_t root_dir_blocks;
    uint32_t data_start;
    uint8_t padding[976]; /* Completa 1024 bytes exactos */
} Superblock;

typedef struct
{
    uint8_t used;         /* 0 = libre, 1 = ocupado */
    uint8_t type;         /* 1 = archivo regular */
    uint16_t permissions; /* ej. 0644 */
    uint32_t size;        /* Tamaño real en bytes */
    int64_t created_at;
    int64_t modified_at;
    uint32_t links_count;
    uint8_t meta_padding[96]; /* Completa 128 bytes de metadatos */

    uint32_t direct[DIRECT_POINTERS]; /* 40 bytes (10 KB) */
    uint32_t single_indirect;         /* 4 bytes (+256 KB) */
    uint32_t double_indirect;         /* 4 bytes (+64 MB) */
    uint8_t inode_padding[80];        /* Completa 256 bytes exactos */
} Inode;

typedef struct
{
    char name[252];     /* Hasta 251 caracteres + '\0' */
    uint32_t inode_num; /* INVALID_INODE si está libre */
} DirectoryEntry;       /* 256 bytes exactos */

#pragma pack(pop)

/* Utilidades de bloques */
int read_block(FILE *fp, uint32_t block_num, void *buffer);
int write_block(FILE *fp, uint32_t block_num, const void *buffer);

/* bitmap.c */
int bitmap_init(FILE *fp, const Superblock *sb);
int bitmap_set(FILE *fp, const Superblock *sb, uint32_t block_num, bool used);
int bitmap_get(FILE *fp, const Superblock *sb, uint32_t block_num);
uint32_t bitmap_count_free(FILE *fp, const Superblock *sb);
uint32_t bitmap_alloc_block(FILE *fp, const Superblock *sb);

/* inode.c */
int inode_read(FILE *fp, const Superblock *sb, uint32_t inode_num, Inode *inode);
int inode_write(FILE *fp, const Superblock *sb, uint32_t inode_num, const Inode *inode);
uint32_t inode_alloc(FILE *fp, const Superblock *sb);
int inode_get_or_alloc_block(FILE *fp, const Superblock *sb, Inode *inode,
                             uint32_t logical_idx, bool allocate, uint32_t *phys_block);
int inode_free_all(FILE *fp, const Superblock *sb, uint32_t inode_num);

/* directory.c */
int dir_init(FILE *fp, const Superblock *sb);
int dir_find(FILE *fp, const Superblock *sb, const char *name, uint32_t *inode_num, uint32_t *entry_idx);
int dir_add(FILE *fp, const Superblock *sb, const char *name, uint32_t inode_num);
int dir_remove(FILE *fp, const Superblock *sb, const char *name);
int dir_list(FILE *fp, const Superblock *sb);

/* file_system.c */
int fs_format(const char *disk_path, uint32_t size_mb);
int fs_copy_rv(const char *src_real_path, const char *dst_virt_name, const char *disk_path);
int fs_copy_vr(const char *src_virt_name, const char *dst_real_path, const char *disk_path);
int fs_list(const char *disk_path);
int fs_delete(const char *virt_name, const char *disk_path);

#endif