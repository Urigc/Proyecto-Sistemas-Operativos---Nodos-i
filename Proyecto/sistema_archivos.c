#include "vfs.h"
#include <stdlib.h>
#include <string.h>

int leer_bloque(FILE *fp, uint32_t num_bloque, void *buffer)
{
    if (fseek(fp, (long)((uint64_t)num_bloque * BLOCK_SIZE), SEEK_SET) != 0)
    {
        return -1;
    }
    return (fread(buffer, 1, BLOCK_SIZE, fp) == BLOCK_SIZE) ? 0 : -1;
}

int escribir_bloque(FILE *fp, uint32_t num_bloque, const void *buffer)
{
    if (fseek(fp, (long)((uint64_t)num_bloque * BLOCK_SIZE), SEEK_SET) != 0)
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

static FILE *abrir_disco_vfs(const char *ruta_disco, const char *modo, Superblock *sb)
{
    FILE *fp = fopen(ruta_disco, modo);
    if (!fp)
    {
        perror("Error al abrir el disco virtual");
        return NULL;
    }
    if (leer_bloque(fp, 0, sb) != 0 || memcmp(sb->magic, MAGIC_STR, MAGIC_LEN) != 0)
    {
        fprintf(stderr, "Error: '%s' no es un disco VFS valido (firma magica invalida).\n", ruta_disco);
        fclose(fp);
        return NULL;
    }
    return fp;
}

int vfs_formatear(const char *ruta_disco, uint32_t tamano_mb, bool forzar)
{
    if (tamano_mb == 0 || tamano_mb > 4096)
    {
        fprintf(stderr, "Error: El tamano del disco debe estar entre 1 MB y 4096 MB.\n");
        return -1;
    }

    uint64_t tamano_bytes = (uint64_t)tamano_mb * 1024ULL * 1024ULL;
    uint32_t total_bloques = (uint32_t)(tamano_bytes / BLOCK_SIZE);

    /* Cálculo de regiones contiguas */
    uint32_t bm_datos_bytes = (total_bloques + 7) / 8;
    uint32_t bm_datos_blqs = (bm_datos_bytes + BLOCK_SIZE - 1) / BLOCK_SIZE;
    uint32_t inicio_inodos = 2 + bm_datos_blqs;
    uint32_t inicio_dir = inicio_inodos + INODE_TABLE_BLOCKS;
    uint32_t inicio_datos = inicio_dir + ROOT_DIR_BLOCKS;

    /* Validar que exista espacio suficiente para regiones de control + área mínima de datos */
    if (total_bloques <= inicio_datos + 16)
    {
        fprintf(stderr, "Error: Tamano insuficiente para alojar las regiones de control y datos.\n");
        return -1;
    }

    /* Confirmación si el archivo ya existe y no se especificó -f */
    if (!forzar)
    {
        FILE *existente = fopen(ruta_disco, "rb");
        if (existente)
        {
            fclose(existente);
            printf("El archivo '%s' ya existe. ¿Desea sobrescribirlo? (s/N): ", ruta_disco);
            int resp = getchar();
            if (resp != 's' && resp != 'S')
            {
                printf("Operacion cancelada.\n");
                return -1;
            }
        }
    }

    FILE *fp = fopen(ruta_disco, "wb+");
    if (!fp)
    {
        perror("Error al crear el archivo binario del disco virtual");
        return -1;
    }

    Superblock sb;
    memset(&sb, 0, sizeof(Superblock));
    memcpy(sb.magic, MAGIC_STR, MAGIC_LEN);
    sb.block_size = BLOCK_SIZE;
    sb.total_blocks = total_bloques;
    sb.total_inodes = TOTAL_INODES;
    sb.free_inodes = TOTAL_INODES;
    sb.total_data_blocks = total_bloques - inicio_datos;
    sb.free_data_blocks = sb.total_data_blocks;
    sb.inode_bitmap_start = 1;
    sb.data_bitmap_start = 2;
    sb.data_bitmap_blocks = bm_datos_blqs;
    sb.inode_table_start = inicio_inodos;
    sb.inode_table_blocks = INODE_TABLE_BLOCKS;
    sb.root_dir_start = inicio_dir;
    sb.root_dir_blocks = ROOT_DIR_BLOCKS;
    sb.data_area_start = inicio_datos;

    /* Inicializar el archivo binario completo en ceros */
    uint8_t ceros[BLOCK_SIZE] = {0};
    for (uint32_t i = 0; i < total_bloques; i++)
    {
        if (fwrite(ceros, 1, BLOCK_SIZE, fp) != BLOCK_SIZE)
        {
            perror("Error inicializando bloques en cero");
            fclose(fp);
            return -1;
        }
    }
    fflush(fp);

    if (escribir_bloque(fp, 0, &sb) != 0 ||
        bitmap_inodos_init(fp, &sb) != 0 ||
        bitmap_datos_init(fp, &sb) != 0 ||
        dir_init(fp, &sb) != 0)
    {
        fprintf(stderr, "Error escribiendo estructuras iniciales del sistema de archivos.\n");
        fclose(fp);
        return -1;
    }

    fclose(fp);
    printf("Disco '%s' formateado correctamente (%u MB | %u bloques totales | %u bloques de datos | %u nodos-i).\n",
           ruta_disco, tamano_mb, sb.total_blocks, sb.total_data_blocks, sb.total_inodes);
    return 0;
}

int vfs_copiar_rv(const char *ruta_disco, const char *ruta_origen_real, const char *nombre_destino_virtual)
{
    size_t len_nombre = strlen(nombre_destino_virtual);
    if (len_nombre == 0 || len_nombre > MAX_FILENAME_LEN)
    {
        fprintf(stderr, "Error: El nombre en el VFS debe tener entre 1 y %d caracteres.\n", MAX_FILENAME_LEN);
        return -1;
    }

    Superblock sb;
    FILE *disco = abrir_disco_vfs(ruta_disco, "rb+", &sb);
    if (!disco)
        return -1;

    /* Rechazar nombres duplicados */
    if (dir_buscar(disco, &sb, nombre_destino_virtual, NULL) == 0)
    {
        fprintf(stderr, "Error: Ya existe un archivo llamado '%s' en el directorio raiz.\n", nombre_destino_virtual);
        fclose(disco);
        return -1;
    }

    FILE *origen = fopen(ruta_origen_real, "rb");
    if (!origen)
    {
        perror("Error al abrir el archivo origen en el sistema anfitrion");
        fclose(disco);
        return -1;
    }

    fseek(origen, 0, SEEK_END);
    long tamano_l = ftell(origen);
    fseek(origen, 0, SEEK_SET);

    if (tamano_l < 0 || (uint64_t)tamano_l > MAX_FILE_SIZE)
    {
        fprintf(stderr, "Error: El archivo excede la capacidad maxima de un nodo-i (%llu bytes).\n",
                (unsigned long long)MAX_FILE_SIZE);
        fclose(origen);
        fclose(disco);
        return -1;
    }

    uint32_t tamano_bytes = (uint32_t)tamano_l;
    uint32_t bloques_datos = (tamano_bytes + BLOCK_SIZE - 1) / BLOCK_SIZE;
    uint32_t bloques_idx = inodo_calcular_bloques_indices(bloques_datos);
    uint32_t bloques_totales = bloques_datos + bloques_idx;

    /* Validar disponibilidad de nodo-i y de bloques (datos + índices indirectos) */
    if (sb.free_inodes == 0)
    {
        fprintf(stderr, "Error: No hay nodos-i libres disponibles.\n");
        fclose(origen);
        fclose(disco);
        return -1;
    }
    if (sb.free_data_blocks < bloques_totales)
    {
        fprintf(stderr, "Error: Espacio insuficiente (requiere %u bloques, disponibles %u).\n",
                bloques_totales, sb.free_data_blocks);
        fclose(origen);
        fclose(disco);
        return -1;
    }

    uint32_t num_inodo = INVALID_INODE;
    if (bitmap_inodos_reservar(disco, &sb, &num_inodo) != 0)
    {
        fprintf(stderr, "Error al reservar un nodo-i libre.\n");
        fclose(origen);
        fclose(disco);
        return -1;
    }

    Inodo inodo;
    memset(&inodo, 0, sizeof(Inodo));
    inodo.ocupado = 1;
    inodo.bloques_datos = bloques_datos;
    inodo.tamano_bytes = tamano_bytes;
    inodo.fecha_creacion = (int64_t)time(NULL);

    uint8_t buffer[BLOCK_SIZE];
    for (uint32_t i = 0; i < bloques_datos; i++)
    {
        memset(buffer, 0, BLOCK_SIZE);
        size_t leidos = fread(buffer, 1, BLOCK_SIZE, origen);
        if (leidos == 0 && ferror(origen))
        {
            fprintf(stderr, "Error leyendo datos del archivo anfitrion.\n");
            inodo_escribir(disco, &sb, num_inodo, &inodo);
            inodo_liberar_todo(disco, &sb, num_inodo);
            escribir_bloque(disco, 0, &sb);
            fclose(origen);
            fclose(disco);
            return -1;
        }

        uint32_t bloque_fisico = 0;
        if (inodo_obtener_o_asignar_bloque(disco, &sb, &inodo, i, true, &bloque_fisico) != 0 ||
            escribir_bloque(disco, bloque_fisico, buffer) != 0)
        {
            fprintf(stderr, "Error asignando o escribiendo bloque %u en el VFS.\n", i);
            inodo_escribir(disco, &sb, num_inodo, &inodo);
            inodo_liberar_todo(disco, &sb, num_inodo);
            escribir_bloque(disco, 0, &sb);
            fclose(origen);
            fclose(disco);
            return -1;
        }
    }

    if (inodo_escribir(disco, &sb, num_inodo, &inodo) != 0 ||
        dir_agregar(disco, &sb, nombre_destino_virtual, num_inodo) != 0 ||
        escribir_bloque(disco, 0, &sb) != 0)
    {
        fprintf(stderr, "Error actualizando metadatos en el VFS.\n");
        inodo_liberar_todo(disco, &sb, num_inodo);
        escribir_bloque(disco, 0, &sb);
        fclose(origen);
        fclose(disco);
        return -1;
    }

    fclose(origen);
    fclose(disco);
    printf("Copiado '%s' -> '%s' (Nodo-i #%u, %u bytes, %u bloques de datos, %u bloques de indices).\n",
           ruta_origen_real, nombre_destino_virtual, num_inodo, tamano_bytes, bloques_datos, bloques_idx);
    return 0;
}

int vfs_copiar_vr(const char *ruta_disco, const char *nombre_origen_virtual, const char *ruta_destino_real)
{
    Superblock sb;
    FILE *disco = abrir_disco_vfs(ruta_disco, "rb", &sb);
    if (!disco)
        return -1;

    uint32_t num_inodo = INVALID_INODE;
    if (dir_buscar(disco, &sb, nombre_origen_virtual, &num_inodo) != 0)
    {
        fprintf(stderr, "Error: El archivo '%s' no existe en el sistema virtual.\n", nombre_origen_virtual);
        fclose(disco);
        return -1;
    }

    Inodo inodo;
    if (inodo_leer(disco, &sb, num_inodo, &inodo) != 0 || !inodo.ocupado)
    {
        fprintf(stderr, "Error leyendo el nodo-i #%u.\n", num_inodo);
        fclose(disco);
        return -1;
    }

    FILE *destino = fopen(ruta_destino_real, "wb");
    if (!destino)
    {
        perror("Error al crear el archivo destino en el sistema anfitrion");
        fclose(disco);
        return -1;
    }

    uint32_t restantes = inodo.tamano_bytes;
    uint8_t buffer[BLOCK_SIZE];

    for (uint32_t i = 0; i < inodo.bloques_datos; i++)
    {
        uint32_t bloque_fisico = 0;
        if (inodo_obtener_o_asignar_bloque(disco, &sb, &inodo, i, false, &bloque_fisico) != 0 ||
            leer_bloque(disco, bloque_fisico, buffer) != 0)
        {
            fprintf(stderr, "Error leyendo el bloque logico %u del VFS.\n", i);
            fclose(destino);
            fclose(disco);
            return -1;
        }

        uint32_t por_escribir = (restantes < BLOCK_SIZE) ? restantes : BLOCK_SIZE;
        if (fwrite(buffer, 1, por_escribir, destino) != por_escribir)
        {
            perror("Error escribiendo el archivo recuperado");
            fclose(destino);
            fclose(disco);
            return -1;
        }
        restantes -= por_escribir;
    }

    fclose(destino);
    fclose(disco);
    printf("Extraido '%s' -> '%s' (%u bytes).\n",
           nombre_origen_virtual, ruta_destino_real, inodo.tamano_bytes);
    return 0;
}

int vfs_borrar(const char *ruta_disco, const char *nombre_virtual)
{
    Superblock sb;
    FILE *disco = abrir_disco_vfs(ruta_disco, "rb+", &sb);
    if (!disco)
        return -1;

    uint32_t num_inodo = INVALID_INODE;
    if (dir_buscar(disco, &sb, nombre_virtual, &num_inodo) != 0)
    {
        fprintf(stderr, "Error: El archivo '%s' no existe en el sistema virtual.\n", nombre_virtual);
        fclose(disco);
        return -1;
    }

    if (inodo_liberar_todo(disco, &sb, num_inodo) != 0 ||
        dir_eliminar(disco, &sb, nombre_virtual) != 0 ||
        escribir_bloque(disco, 0, &sb) != 0)
    {
        fprintf(stderr, "Error liberando recursos de '%s'.\n", nombre_virtual);
        fclose(disco);
        return -1;
    }

    fclose(disco);
    printf("Archivo '%s' eliminado y recursos liberados correctamente.\n", nombre_virtual);
    return 0;
}

int vfs_listar(const char *ruta_disco)
{
    Superblock sb;
    FILE *disco = abrir_disco_vfs(ruta_disco, "rb", &sb);
    if (!disco)
        return -1;

    int res = dir_listar(disco, &sb);
    fclose(disco);
    return res;
}