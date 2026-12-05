#include "fsys.h"
#include <stdlib.h>
#include <string.h>

int read_block(FILE *fp, uint32_t block_num, void *buffer)
{
    if (fseek(fp, (long)((uint64_t)block_num * BLOCK_SIZE), SEEK_SET) != 0)
    {
        return -1;
    }
    return (fread(buffer, 1, BLOCK_SIZE, fp) == BLOCK_SIZE) ? 0 : -1;
}

int write_block(FILE *fp, uint32_t block_num, const void *buffer)
{
    if (fseek(fp, (long)((uint64_t)block_num * BLOCK_SIZE), SEEK_SET) != 0)
    {
        return -1;
    }
    if (fwrite(buffer, 1, BLOCK_SIZE, fp) != BLOCK_SIZE)
    {
        return -1;
    }
    fflush(fp);
    return 0;
}

static FILE *open_disk(const char *disk_path, const char *mode, Superblock *sb)
{
    FILE *fp = fopen(disk_path, mode);
    if (!fp)
    {
        perror("Error al abrir el disco virtual");
        return NULL;
    }
    if (read_block(fp, 0, sb) != 0 || sb->magic != MAGIC_NUMBER)
    {
        fprintf(stderr, "Error: '%s' no es un disco virtual válido o no está formateado.\n", disk_path);
        fclose(fp);
        return NULL;
    }
    return fp;
}

static uint32_t calculate_needed_blocks(uint32_t data_blocks)
{
    uint32_t total = data_blocks;
    if (data_blocks > DIRECT_POINTERS)
    {
        total += 1; /* Bloque indirecto simple */
    }
    if (data_blocks > DIRECT_POINTERS + PTRS_PER_BLOCK)
    {
        uint32_t dbl_data = data_blocks - (DIRECT_POINTERS + PTRS_PER_BLOCK);
        uint32_t l2_blocks = (dbl_data + PTRS_PER_BLOCK - 1) / PTRS_PER_BLOCK;
        total += 1 + l2_blocks; /* Bloque L1 + bloques L2 */
    }
    return total;
}

int fs_format(const char *disk_path, uint32_t size_mb)
{
    if (size_mb == 0 || size_mb > 2048)
    {
        fprintf(stderr, "Error: El tamaño del disco debe estar entre 1 MB y 2048 MB.\n");
        return -1;
    }

    FILE *fp = fopen(disk_path, "wb+");
    if (!fp)
    {
        perror("Error al crear el archivo de disco");
        return -1;
    }

    uint64_t disk_size = (uint64_t)size_mb * 1024ULL * 1024ULL;
    uint32_t total_blocks = (uint32_t)(disk_size / BLOCK_SIZE);
    uint32_t bm_bytes = (total_blocks + 7) / 8;
    uint32_t bm_blocks = (bm_bytes + BLOCK_SIZE - 1) / BLOCK_SIZE;

    Superblock sb;
    memset(&sb, 0, sizeof(Superblock));
    sb.magic = MAGIC_NUMBER;
    sb.disk_size = disk_size;
    sb.block_size = BLOCK_SIZE;
    sb.total_blocks = total_blocks;
    sb.inode_table_start = INODE_TABLE_START;
    sb.inode_table_blocks = INODE_TABLE_BLOCKS;
    sb.bitmap_start = BITMAP_START;
    sb.bitmap_blocks = bm_blocks;
    sb.root_dir_start = BITMAP_START + bm_blocks;
    sb.root_dir_blocks = ROOT_DIR_BLOCKS;
    sb.data_start = sb.root_dir_start + sb.root_dir_blocks;

    if (sb.data_start >= sb.total_blocks)
    {
        fprintf(stderr, "Error: El tamaño del disco es demasiado pequeño para los metadatos.\n");
        fclose(fp);
        return -1;
    }

    /* Llenar el archivo contenedor con ceros */
    uint8_t zero[BLOCK_SIZE] = {0};
    for (uint32_t i = 0; i < total_blocks; i++)
    {
        if (fwrite(zero, 1, BLOCK_SIZE, fp) != BLOCK_SIZE)
        {
            perror("Error escribiendo bloques iniciales");
            fclose(fp);
            return -1;
        }
    }

    if (write_block(fp, 0, &sb) != 0 ||
        bitmap_init(fp, &sb) != 0 ||
        dir_init(fp, &sb) != 0)
    {
        fprintf(stderr, "Error inicializando estructuras del sistema de archivos.\n");
        fclose(fp);
        return -1;
    }

    fclose(fp);
    printf("Disco '%s' formateado correctamente (%u MB, %u bloques totales, %u libres).\n",
           disk_path, size_mb, total_blocks, total_blocks - sb.data_start);
    return 0;
}

int fs_copy_rv(const char *src_real_path, const char *dst_virt_name, const char *disk_path)
{
    if (strlen(dst_virt_name) == 0 || strlen(dst_virt_name) >= sizeof(((DirectoryEntry *)0)->name))
    {
        fprintf(stderr, "Error: Nombre de archivo destino inválido (máx. 251 caracteres).\n");
        return -1;
    }

    Superblock sb;
    FILE *disk = open_disk(disk_path, "rb+", &sb);
    if (!disk)
        return -1;

    if (dir_find(disk, &sb, dst_virt_name, NULL, NULL) == 0)
    {
        fprintf(stderr, "Error: El archivo '%s' ya existe en el disco virtual.\n", dst_virt_name);
        fclose(disk);
        return -1;
    }

    FILE *src = fopen(src_real_path, "rb");
    if (!src)
    {
        perror("Error al abrir el archivo origen");
        fclose(disk);
        return -1;
    }

    fseek(src, 0, SEEK_END);
    long file_size_l = ftell(src);
    fseek(src, 0, SEEK_SET);

    if (file_size_l < 0 || (uint64_t)file_size_l > MAX_FILE_SIZE)
    {
        fprintf(stderr, "Error: El archivo excede el tamaño máximo permitido (~64.26 MB).\n");
        fclose(src);
        fclose(disk);
        return -1;
    }

    uint32_t file_size = (uint32_t)file_size_l;
    uint32_t data_blocks = (file_size + BLOCK_SIZE - 1) / BLOCK_SIZE;
    uint32_t total_needed = calculate_needed_blocks(data_blocks);

    if (bitmap_count_free(disk, &sb) < total_needed)
    {
        fprintf(stderr, "Error: Espacio insuficiente en el disco virtual.\n");
        fclose(src);
        fclose(disk);
        return -1;
    }

    uint32_t inode_num = inode_alloc(disk, &sb);
    if (inode_num == INVALID_INODE)
    {
        fprintf(stderr, "Error: No hay i-nodos libres disponibles.\n");
        fclose(src);
        fclose(disk);
        return -1;
    }

    Inode inode;
    memset(&inode, 0, sizeof(Inode));
    inode.used = 1;
    inode.type = 1;
    inode.permissions = 0644;
    inode.size = file_size;
    inode.created_at = (int64_t)time(NULL);
    inode.modified_at = inode.created_at;
    inode.links_count = 1;

    uint8_t buffer[BLOCK_SIZE];
    for (uint32_t i = 0; i < data_blocks; i++)
    {
        memset(buffer, 0, BLOCK_SIZE);
        size_t bytes_read = fread(buffer, 1, BLOCK_SIZE, src);
        if (bytes_read == 0 && ferror(src))
        {
            fprintf(stderr, "Error leyendo el archivo origen.\n");
            inode_write(disk, &sb, inode_num, &inode);
            inode_free_all(disk, &sb, inode_num);
            fclose(src);
            fclose(disk);
            return -1;
        }

        uint32_t phys_block = 0;
        if (inode_get_or_alloc_block(disk, &sb, &inode, i, true, &phys_block) != 0 ||
            write_block(disk, phys_block, buffer) != 0)
        {
            fprintf(stderr, "Error asignando o escribiendo bloques en el disco virtual.\n");
            inode_write(disk, &sb, inode_num, &inode);
            inode_free_all(disk, &sb, inode_num);
            fclose(src);
            fclose(disk);
            return -1;
        }
    }

    if (inode_write(disk, &sb, inode_num, &inode) != 0 ||
        dir_add(disk, &sb, dst_virt_name, inode_num) != 0)
    {
        fprintf(stderr, "Error registrando el archivo en el directorio raíz.\n");
        inode_free_all(disk, &sb, inode_num);
        fclose(src);
        fclose(disk);
        return -1;
    }

    fclose(src);
    fclose(disk);
    printf("Archivo '%s' copiado como '%s' (%u bytes, i-nodo #%u).\n",
           src_real_path, dst_virt_name, file_size, inode_num);
    return 0;
}

int fs_copy_vr(const char *src_virt_name, const char *dst_real_path, const char *disk_path)
{
    Superblock sb;
    FILE *disk = open_disk(disk_path, "rb", &sb);
    if (!disk)
        return -1;

    uint32_t inode_num = INVALID_INODE;
    if (dir_find(disk, &sb, src_virt_name, &inode_num, NULL) != 0)
    {
        fprintf(stderr, "Error: El archivo '%s' no existe en el disco virtual.\n", src_virt_name);
        fclose(disk);
        return -1;
    }

    Inode inode;
    if (inode_read(disk, &sb, inode_num, &inode) != 0 || !inode.used)
    {
        fprintf(stderr, "Error al leer el i-nodo #%u.\n", inode_num);
        fclose(disk);
        return -1;
    }

    FILE *dst = fopen(dst_real_path, "wb");
    if (!dst)
    {
        perror("Error al crear el archivo de salida");
        fclose(disk);
        return -1;
    }

    uint32_t remaining = inode.size;
    uint32_t data_blocks = (inode.size + BLOCK_SIZE - 1) / BLOCK_SIZE;
    uint8_t buffer[BLOCK_SIZE];

    for (uint32_t i = 0; i < data_blocks; i++)
    {
        uint32_t phys_block = 0;
        if (inode_get_or_alloc_block(disk, &sb, &inode, i, false, &phys_block) != 0 ||
            read_block(disk, phys_block, buffer) != 0)
        {
            fprintf(stderr, "Error leyendo el bloque %u del archivo virtual.\n", i);
            fclose(dst);
            fclose(disk);
            return -1;
        }

        uint32_t to_write = (remaining < BLOCK_SIZE) ? remaining : BLOCK_SIZE;
        if (fwrite(buffer, 1, to_write, dst) != to_write)
        {
            perror("Error escribiendo el archivo recuperado");
            fclose(dst);
            fclose(disk);
            return -1;
        }
        remaining -= to_write;
    }

    fclose(dst);
    fclose(disk);
    printf("Archivo '%s' recuperado en '%s' (%u bytes).\n",
           src_virt_name, dst_real_path, inode.size);
    return 0;
}

int fs_list(const char *disk_path)
{
    Superblock sb;
    FILE *disk = open_disk(disk_path, "rb", &sb);
    if (!disk)
        return -1;

    int res = dir_list(disk, &sb);
    fclose(disk);
    return res;
}

int fs_delete(const char *virt_name, const char *disk_path)
{
    Superblock sb;
    FILE *disk = open_disk(disk_path, "rb+", &sb);
    if (!disk)
        return -1;

    uint32_t inode_num = INVALID_INODE;
    if (dir_find(disk, &sb, virt_name, &inode_num, NULL) != 0)
    {
        fprintf(stderr, "Error: El archivo '%s' no existe en el disco virtual.\n", virt_name);
        fclose(disk);
        return -1;
    }

    if (inode_free_all(disk, &sb, inode_num) != 0 ||
        dir_remove(disk, &sb, virt_name) != 0)
    {
        fprintf(stderr, "Error eliminando '%s'.\n", virt_name);
        fclose(disk);
        return -1;
    }

    fclose(disk);
    printf("Archivo '%s' eliminado correctamente.\n", virt_name);
    return 0;
}