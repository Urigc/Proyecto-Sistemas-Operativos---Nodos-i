# 📁 Sistema de Archivos Virtual (VFS) Basado en Nodos-i

| Datos Académicos          | Detalle                                                              |
| :------------------------ | :------------------------------------------------------------------- |
| **Institución**           | Instituto Politécnico Nacional — Escuela Superior de Cómputo (ESCOM) |
| **Unidad de Aprendizaje** | Sistemas Operativos                                                  |
| **Grupo**                 | 4CM1                                                                 |
| **Profesor**              | Rolando Quintero                                                     |
| **Integrante 1**          | Uriel González Casiano                                               |
| **Integrante 2**          | Sebastián Moreno Saenz                                               |

---

## 📋 Descripción General

Este proyecto implementa un **sistema de archivos virtual plano en espacio de usuario** que simula el comportamiento de un medio de almacenamiento secundario mediante un archivo binario contenedor (`.vfs`). El sistema permite formatear discos virtuales, copiar archivos desde y hacia el sistema anfitrión, listar el inventario y eliminar archivos, utilizando **nodos-i con redireccionamiento multinivel**, **mapas de bits** y **acceso directo por bloque** (`fseek` / `fread` / `fwrite`) sin cargar el disco completo en memoria RAM.

## 🎯 Objetivo del Proyecto

Desarrollar un sistema de archivos funcional que demuestre los conceptos fundamentales de gestión de almacenamiento persistente:

- Abstracción de disco mediante archivo contenedor binario
- Gestión de bloques de tamaño fijo de 1 KB mediante acceso directo (`fseek`/`fread`/`fwrite`)
- Estructura de nodos-i con apuntadores directos, indirecto simple e indirecto doble
- Operaciones básicas de archivos (`formatear`, `copiar rv/vr`, `listar`, `borrar`)
- Manejo de espacio libre mediante mapas de bits independientes (nodos-i y bloques de datos)

## 🏗️ Arquitectura del Sistema

### Especificaciones Técnicas

| Parámetro                         | Valor                      |
| --------------------------------- | -------------------------- |
| **Tamaño de bloque ($B$)**        | 1 KB (1,024 bytes)         |
| **Tamaño de apuntador**           | 4 bytes (`uint32_t`)       |
| **Apuntadores por bloque índice** | 256 apuntadores            |
| **Total de nodos-i ($I$)**        | 128 nodos-i (64 bytes c/u) |
| **Longitud máxima de nombre**     | 27 caracteres + `'\0'`     |
| **Capacidad máxima por archivo**  | 65,802 bloques (~64.26 MB) |

### Estructura del Nodo-i (`struct Inodo` — 64 bytes)

Cada archivo tiene su propio nodo-i con la siguiente estructura:

```text
┌────────────────────────────────────────────────┐
│              METADATOS (16 bytes)              │
│  - Estado de ocupación (1 bit: 0 o 1)          │
│  - Bloques de datos asignados (31 bits)        │
│  - Tamaño exacto en bytes (uint32_t)           │
│  - Marca de tiempo de creación (int64_t)       │
├────────────────────────────────────────────────┤
│        10 APUNTADORES DIRECTOS (40 bytes)      │
│  - Apuntan directamente a bloques de datos     │
│  - Capacidad: 10 KB                            │
├────────────────────────────────────────────────┤
│      1 APUNTADOR INDIRECTO SIMPLE (4 bytes)    │
│  - Apunta a bloque índice con 256 apuntadores  │
│  - Capacidad: 256 KB                           │
├────────────────────────────────────────────────┤
│      1 APUNTADOR INDIRECTO DOBLE (4 bytes)     │
│  - Apunta a bloque índice L1 (256 apuntadores) │
│  - Cada uno apunta a bloque L2 (256 punteros)  │
│  - Capacidad: 64 MB (65,536 bloques)           │
└────────────────────────────────────────────────┘
```

**Capacidad máxima por archivo:** $10 + 256 + (256 \times 256) = 65,802\text{ bloques} \approx 64.26\text{ MB}$

### Layout del Disco Virtual

El archivo `.vfs` se organiza internamente en **6 regiones contiguas** a partir del bloque `0`:

```text
┌─────────────────────────────────────────────────────┐
│ Bloque 0: SUPERBLOQUE                               │
│ - Firma mágica ("VFS_INODE_ESCOM")                  │
│ - Tamaño de bloque (1024) y total de bloques (N)    │
│ - Total y libres de nodos-i (I = 128)               │
│ - Total y libres de bloques de datos                │
│ - Offsets de inicio de cada región                  │
├─────────────────────────────────────────────────────┤
│ Bloque 1: BITMAP DE NODOS-I                         │
│ - 1 bit por nodo-i (0 = libre, 1 = ocupado)         │
├─────────────────────────────────────────────────────┤
│ Bloques 2..k: BITMAP DE DATOS                       │
│ - 1 bit por bloque del área de datos                │
│ - 0 = libre, 1 = ocupado                            │
├─────────────────────────────────────────────────────┤
│ Bloques k+1..m: TABLA DE NODOS-I                    │
│ - Arreglo contiguo de 128 nodos-i (64 bytes c/u)    │
│ - Ocupa 8 bloques (16 nodos-i por bloque)           │
├─────────────────────────────────────────────────────┤
│ Bloques m+1..r: DIRECTORIO RAÍZ PLANO               │
│ - 128 entradas de 32 bytes [nombre[28], num_inodo]  │
│ - Ocupa 4 bloques (32 entradas por bloque)          │
├─────────────────────────────────────────────────────┤
│ Bloques r+1..N-1: ÁREA DE DATOS                     │
│ - Almacena bloques de contenido crudo de archivos   │
│ - Almacena bloques de índices (simple y doble)      │
└─────────────────────────────────────────────────────┘
```

## 🚀 Comandos Disponibles

### 1. Formatear el disco virtual

```bash
./vfs formatear <archivo_disco> <tamano_MB> [-f]
```

**Ejemplo:**

```bash
./vfs formatear sistema.vfs 8
```

**Qué hace:**

- Verifica que el tamaño solicitado sea suficiente para alojar las regiones de control y datos
- Si el archivo ya existe, solicita confirmación antes de sobrescribirlo (o usa `-f` para forzar)
- Crea el archivo binario inicializado en ceros
- Inicializa el Superbloque con la firma `"VFS_INODE_ESCOM"`, los mapas de bits, la tabla de nodos-i y el directorio raíz vacío

---

### 2. Copiar archivo del sistema real al virtual (`rv`)

```bash
./vfs copiar rv <archivo_disco> <archivo_origen> <archivo_destino>
```

**Ejemplo:**

```bash
./vfs copiar rv sistema.vfs ./documento.pdf doc_clase.pdf
```

**Qué hace:**

- Valida que el nombre no esté duplicado ($\le 27$ caracteres) y que existan nodos-i y bloques libres suficientes (contemplando datos + bloques de índices)
- Reserva un nodo-i libre en el bitmap
- Divide el archivo origen en bloques de 1 KB y los escribe en bloques libres del Área de Datos
- Llena secuencialmente los 10 apuntadores directos, el indirecto simple y el indirecto doble
- Registra la entrada `[doc_clase.pdf -> nodo-i #X]` en el directorio raíz

---

### 3. Copiar archivo del virtual al sistema real (`vr`)

```bash
./vfs copiar vr <archivo_disco> <archivo_origen> <archivo_destino>
```

**Ejemplo:**

```bash
./vfs copiar vr sistema.vfs doc_clase.pdf ./copia_documento.pdf
```

**Qué hace:**

- Busca `doc_clase.pdf` en el directorio raíz y obtiene su número de nodo-i
- Recorre en orden lógico los apuntadores directos, indirecto simple e indirecto doble
- Escribe exactamente `tamano_bytes` en el archivo de salida del sistema anfitrión

**⚠️ Importante:** El archivo recuperado es bit a bit idéntico al original (`sha256sum` idéntico).

---

### 4. Listar archivos en el disco virtual

```bash
./vfs listar <archivo_disco>
```

**Ejemplo:**

```bash
./vfs listar sistema.vfs
```

**Salida esperada:**

```text
Nombre                       | Nodo-i | Tamano (bytes) | Bloques datos   | Bloques indices  | Fecha de creacion
-----------------------------+--------+----------------+-----------------+------------------+---------------------
peq.bin                      | 0      | 8192           | 8               | 0                | 2026-12-05 10:15:02
med.bin                      | 1      | 51200          | 50              | 1                | 2026-12-05 10:15:08
gra.bin                      | 2      | 614400         | 600             | 4                | 2026-12-05 10:15:14
-------------------------------------------------------------------------------------------------------------------
Resumen del Sistema Virtual:
  Nodos-i libres/totales : 125 / 128
  Bloques libres/totales : 7514 / 8176 (Area de Datos; Total disco: 8192 bloques)
  Espacio disponible     : 7694336 bytes (7514.00 KB)
```

---

### 5. Eliminar archivo del disco virtual

```bash
./vfs borrar <archivo_disco> <nombre_archivo_virtual>
```

**Ejemplo:**

```bash
./vfs borrar sistema.vfs doc_clase.pdf
```

**Qué hace:**

- Localiza el archivo en el directorio raíz y lee su nodo-i
- Libera en el mapa de bits de datos todos los bloques directos, los datos + bloque del indirecto simple, y los datos + bloques L2 + bloque L1 del indirecto doble
- Libera el nodo-i en su mapa de bits, limpia la entrada del directorio raíz y actualiza los contadores del Superbloque

---

## 💻 Compilación y Ejecución

### Requisitos

- Compilador de C estándar (`gcc` o `clang`)
- Sistema operativo Unix-like (Linux, macOS, WSL en Windows)

### Estructura del Proyecto

```text
.
├── README.md                 # Documentación general del repositorio
└── Proyecto/
    ├── vfs.h                 # Estructuras empaquetadas (Superblock, Inodo, EntradaDirectorio) y prototipos
    ├── main.c                # Interfaz de línea de comandos (argc/argv)
    ├── sistema_archivos.c    # Operaciones principales (formatear, copiar, borrar, listar) y E/S por bloque
    ├── inodo.c               # Gestión de nodos-i, resolución multinivel y liberación de índices
    ├── bitmap.c              # Mapas de bits para nodos-i y bloques de datos
    ├── directorio.c          # Operaciones sobre el directorio raíz plano
    ├── Makefile              # Automatización de compilación
    └── PRUEBAS.md            # Guía rápida de validación y casos de prueba
```

### Compilar

```bash
cd Proyecto
make
```

O manualmente:

```bash
gcc -Wall -Wextra -std=c11 -O2 -o vfs main.c sistema_archivos.c inodo.c bitmap.c directorio.c
```

---

## 🔍 Detalles de Implementación

### Manejo de Archivos Grandes

Cuando un archivo excede los 10 bloques directos:

1. **$\le 10\text{ KB}$ (1 a 10 bloques):** Usa únicamente `directos[0..9]` (`0` bloques de índices).
2. **$10\text{ KB} - 266\text{ KB}$ (11 a 266 bloques):** Activa `indirecto_simple` (1 bloque índice con 256 apuntadores).
3. **$266\text{ KB} - 64.26\text{ MB}$ (267 a 65,802 bloques):** Activa `indirecto_doble` (1 bloque índice L1 + hasta 256 bloques índice L2).

### Mapas de Bits y Acceso Directo por Bloques

- El archivo `.vfs` **nunca se carga completo en RAM**; cada operación posiciona el cursor con `fseek` en múltiplos exactos de 1,024 bytes.
- El escaneo de bloques libres en `bitmap.c` lee palabras completas de 32 bits (`uint32_t`) para saltar bloques llenos (`0xFFFFFFFF`).

### Entradas de Directorio

Cada entrada en el directorio raíz ocupa 32 bytes exactos:

```c
typedef struct {
    char     nombre[28];   // Hasta 27 caracteres + '\0'
    uint32_t num_inodo;    // 0xFFFFFFFF si la entrada está libre
} EntradaDirectorio;
```

---

## 📊 Ejemplo de Uso Completo

```bash
# 1. Crear disco virtual de 8 MB
./vfs formatear sistema.vfs 8

# 2. Copiar archivos al disco
./vfs copiar rv sistema.vfs documento.pdf archivo1.pdf
./vfs copiar rv sistema.vfs foto.jpg imagen.jpg

# 3. Listar contenido y estadísticas
./vfs listar sistema.vfs

# 4. Recuperar un archivo al sistema real
./vfs copiar vr sistema.vfs archivo1.pdf documento_recuperado.pdf

# 5. Verificar integridad binaria exacta
sha256sum documento.pdf documento_recuperado.pdf

# 6. Eliminar un archivo y liberar bloques
./vfs borrar sistema.vfs imagen.jpg
./vfs listar sistema.vfs
```

---

## 🧪 Consideraciones de Pruebas

### Casos de Prueba de Escalonamiento Obligatorio

1. **Archivo pequeño ($\le 10\text{ KB}$):** Solo emplea apuntadores directos.
2. **Archivo mediano ($\approx 50\text{ KB}$):** Activa el apuntador indirecto simple.
3. **Archivo grande ($\ge 500\text{ KB}$):** Activa el apuntador indirecto doble (nivel 1 y nivel 2).
4. **Ciclos de escritura/borrado:** Verificar que al borrar todos los archivos los contadores de `Nodos-i libres` y `Bloques libres` regresen exactamente a su valor inicial sin fugas.
5. **Validaciones:** Nombres duplicados, nombres $> 27$ caracteres, archivos inexistentes y disco lleno.

---

## 📚 Conceptos Teóricos Aplicados

- ✅ **Abstracción de almacenamiento:** Disco físico $\rightarrow$ Archivo contenedor binario `.vfs`
- ✅ **E/S directa por bloque:** Lectura y escritura posicionada mediante `fseek`/`fread`/`fwrite`
- ✅ **Nodos-i:** Separación de metadatos y apuntadores de bloque
- ✅ **Redireccionamiento multinivel:** Directo, indirecto simple e indirecto doble
- ✅ **Mapas de bits:** Control independiente de nodos-i libres y bloques de datos libres
- ✅ **Directorio plano:** Asociación fija `[nombre -> num_inodo]`

---

## 🐛 Limitaciones Conocidas

- **Directorio plano:** No soporta jerarquía de subdirectorios; todos los archivos residen en el directorio raíz.
- **Longitud de nombre:** Máximo 27 caracteres por archivo.
- **Sin journaling:** Una interrupción abrupta durante la escritura no cuenta con bitácora de recuperación.
