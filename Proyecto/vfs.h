#ifndef VFS_H
#define VFS_H

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <time.h>

#define BLOCK_SIZE 1024
#define MAGIC_STR "VFS_INODE_ESCOM"
#define MAGIC_LEN 16

#define TOTAL_INODES 128
#define INODE_SIZE 64
#define INODES_PER_BLOCK (BLOCK_SIZE / INODE_SIZE)           /* 16 nodos-i por bloque */
#define INODE_TABLE_BLOCKS (TOTAL_INODES / INODES_PER_BLOCK) /* 8 bloques */

#define MAX_FILENAME_LEN 27
#define DIR_ENTRY_SIZE 32
#define ENTRIES_PER_BLOCK (BLOCK_SIZE / DIR_ENTRY_SIZE)    /* 32 entradas por bloque */
#define ROOT_DIR_BLOCKS (TOTAL_INODES / ENTRIES_PER_BLOCK) /* 4 bloques */
#define INVALID_INODE 0xFFFFFFFFU

#define DIRECT_POINTERS 10
#define PTRS_PER_BLOCK (BLOCK_SIZE / sizeof(uint32_t))                                         /* 256 apuntadores */
#define MAX_FILE_BLOCKS (DIRECT_POINTERS + PTRS_PER_BLOCK + (PTRS_PER_BLOCK * PTRS_PER_BLOCK)) /* 65,802 */
#define MAX_FILE_SIZE ((uint64_t)MAX_FILE_BLOCKS * BLOCK_SIZE)                                 /* ~64.26 MB */

#pragma pack(push, 1)

/* Región 1: Superbloque (Bloque 0 - 1024 bytes exactos) */
typedef struct
{
    char magic[MAGIC_LEN];      /* "VFS_INODE_ESCOM" */
    uint32_t block_size;        /* B = 1024 */
    uint32_t total_blocks;      /* N */
    uint32_t total_inodes;      /* I = 128 */
    uint32_t free_inodes;       /* Contador de nodos-i libres */
    uint32_t total_data_blocks; /* Total de bloques en Región 6 */
    uint32_t free_data_blocks;  /* Contador de bloques de datos libres */

    /* Desplazamientos de inicio (en bloques) de cada región */
    uint32_t inode_bitmap_start; /* Bloque 1 */
    uint32_t data_bitmap_start;  /* Bloque 2 */
    uint32_t data_bitmap_blocks; /* Cantidad de bloques del bitmap de datos */
    uint32_t inode_table_start;  /* k + 1 */
    uint32_t inode_table_blocks; /* 8 bloques */
    uint32_t root_dir_start;     /* m + 1 */
    uint32_t root_dir_blocks;    /* 4 bloques */
    uint32_t data_area_start;    /* r + 1 */

    uint8_t padding[952]; /* Completa 1024 bytes */
} Superblock;

/* Región 4: Estructura del Nodo-i (64 bytes exactos) */
typedef struct
{
    uint32_t ocupado : 1;               /* 0 = libre, 1 = ocupado */
    uint32_t bloques_datos : 31;        /* Cantidad de bloques de datos asignados */
    uint32_t tamano_bytes;              /* Tamaño exacto del archivo en bytes */
    int64_t fecha_creacion;             /* Marca de tiempo de creación */
    uint32_t directos[DIRECT_POINTERS]; /* 10 apuntadores directos (10 KB) */
    uint32_t indirecto_simple;          /* 1 apuntador indirecto simple (+256 KB) */
    uint32_t indirecto_doble;           /* 1 apuntador indirecto doble (+64 MB) */
} Inodo;

/* Región 5: Entrada del Directorio Raíz Plano (32 bytes exactos) */
typedef struct
{
    char nombre[MAX_FILENAME_LEN + 1]; /* Máx. 27 caracteres + '\0' */
    uint32_t num_inodo;                /* INVALID_INODE si está libre */
} EntradaDirectorio;

#pragma pack(pop)

/* Verificaciones en tiempo de compilación */
_Static_assert(sizeof(Superblock) == BLOCK_SIZE, "Superblock debe medir 1024 bytes");
_Static_assert(sizeof(Inodo) == INODE_SIZE, "Inodo debe medir 64 bytes");
_Static_assert(sizeof(EntradaDirectorio) == DIR_ENTRY_SIZE, "EntradaDirectorio debe medir 32 bytes");

/* Operaciones de E/S directa por bloque */
int leer_bloque(FILE *fp, uint32_t num_bloque, void *buffer);
int escribir_bloque(FILE *fp, uint32_t num_bloque, const void *buffer);

/* bitmap.c */
int bitmap_inodos_init(FILE *fp, const Superblock *sb);
int bitmap_inodos_set(FILE *fp, const Superblock *sb, uint32_t num_inodo, bool ocupado);
int bitmap_inodos_reservar(FILE *fp, Superblock *sb, uint32_t *num_inodo_out);

int bitmap_datos_init(FILE *fp, const Superblock *sb);
int bitmap_datos_set(FILE *fp, const Superblock *sb, uint32_t bloque_fisico, bool ocupado);
uint32_t bitmap_datos_reservar_bloque(FILE *fp, Superblock *sb);

/* inodo.c */
int inodo_leer(FILE *fp, const Superblock *sb, uint32_t num_inodo, Inodo *inodo);
int inodo_escribir(FILE *fp, const Superblock *sb, uint32_t num_inodo, const Inodo *inodo);
uint32_t inodo_calcular_bloques_indices(uint32_t bloques_datos);
int inodo_obtener_o_asignar_bloque(FILE *fp, Superblock *sb, Inodo *inodo,
                                   uint32_t idx_logico, bool asignar, uint32_t *bloque_fisico);
int inodo_liberar_todo(FILE *fp, Superblock *sb, uint32_t num_inodo);

/* directorio.c */
int dir_init(FILE *fp, const Superblock *sb);
int dir_buscar(FILE *fp, const Superblock *sb, const char *nombre, uint32_t *num_inodo_out);
int dir_agregar(FILE *fp, const Superblock *sb, const char *nombre, uint32_t num_inodo);
int dir_eliminar(FILE *fp, const Superblock *sb, const char *nombre);
int dir_listar(FILE *fp, const Superblock *sb);

/* sistema_archivos.c */
int vfs_formatear(const char *ruta_disco, uint32_t tamano_mb, bool forzar);
int vfs_copiar_rv(const char *ruta_disco, const char *ruta_origen_real, const char *nombre_destino_virtual);
int vfs_copiar_vr(const char *ruta_disco, const char *nombre_origen_virtual, const char *ruta_destino_real);
int vfs_borrar(const char *ruta_disco, const char *nombre_virtual);
int vfs_listar(const char *ruta_disco);

#endif