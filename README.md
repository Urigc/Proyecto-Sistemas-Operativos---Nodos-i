# 📁 Sistema de Archivos Virtual - Proyecto de Sistemas Operativos

## 📋 Descripción General

Este proyecto implementa un **sistema de archivos virtual en espacio de usuario** que simula el comportamiento de un disco duro mediante un archivo contenedor. El sistema permite crear, copiar, listar y eliminar archivos dentro de un disco virtual de 100MB, utilizando una estructura de **i-nodos con redireccionamiento múltiple** para gestionar el almacenamiento de bloques.

## 🎯 Objetivo del Proyecto

Desarrollar un sistema de archivos funcional que demuestre los conceptos fundamentales de gestión de almacenamiento persistente:
- Abstracción de disco mediante archivo contenedor
- Gestión de bloques de datos
- Estructura de i-nodos con punteros directos e indirectos
- Operaciones básicas de archivos (crear, copiar, listar, eliminar)
- Manejo de espacio libre mediante mapa de bits

## 🏗️ Arquitectura del Sistema

### Especificaciones Técnicas

| Parámetro | Valor |
|-----------|-------|
| **Tamaño del disco virtual** | 100 MB (102,400 KB) |
| **Tamaño de bloque** | 1 KB (1024 bytes) |
| **Total de bloques** | 102,400 bloques |
| **Tamaño de puntero** | 4 bytes (32 bits) |
| **Punteros por bloque indirecto** | 256 punteros |

### Estructura del I-nodo

Cada archivo tiene su propio i-nodo con la siguiente estructura:
```
┌─────────────────────────────────────┐
│         METADATOS (128 bytes)       │
│  - Tipo de archivo                  │
│  - Permisos                         │
│  - Tamaño en bytes                  │
│  - Fechas (creación, modificación)  │
│  - Contador de enlaces              │
├─────────────────────────────────────┤
│    10 PUNTEROS DIRECTOS (40 bytes)  │
│  - Apuntan directamente a bloques   │
│  - Capacidad: 10 KB                 │
├─────────────────────────────────────┤
│  1 PUNTERO INDIRECTO SIMPLE         │
│  - Apunta a bloque con 256 punteros │
│  - Capacidad: 256 KB                │
├─────────────────────────────────────┤
│  1 PUNTERO INDIRECTO DOBLE          │
│  - Apunta a bloque con 256 punteros │
│  - Cada uno apunta a otro bloque    │
│  - Capacidad: 64 MB                 │
└─────────────────────────────────────┘

**Capacidad máxima por archivo:** ~64.26 MB

### Layout del Disco Virtual

El archivo `.disc` se organiza internamente así:

┌─────────────────────────────────────┐
│ Bloque 0: SUPERBLOQUE               │
│ - Magic number                       │
│ - Tamaño total del disco             │
│ - Tamaño de bloque                   │
│ - Número total de bloques            │
│ - Ubicación de tabla de i-nodos      │
│ - Ubicación del mapa de bits         │
├─────────────────────────────────────┤
│ Bloques 1-10: TABLA DE I-NODOS      │
│ - Almacena todos los i-nodos         │
│ - Cada i-nodo: 256 bytes             │
├─────────────────────────────────────┤
│ Bloques 11-20: MAPA DE BITS         │
│ - 1 bit por bloque                   │
│ - 1 = ocupado, 0 = libre             │
├─────────────────────────────────────┤
│ Bloque 21: DIRECTORIO RAÍZ          │
│ - Lista de entradas [nombre, i-nodo] │
├─────────────────────────────────────┤
│ Bloques 22-102,399: ZONA DE DATOS   │
│ - Almacena bloques de archivos       │
│ - Almacena bloques de directorios    │
│ - Almacena bloques indirectos        │
└─────────────────────────────────────┘
```
## 🚀 Comandos Disponibles

### 1. Formatear el disco virtual

```bash
./fsys format -t <tamaño_en_MB> <nombre_archivo.disc>

**Ejemplo:**
```bash
./fsys format -t 100 mi_disco.disc
```

**Qué hace:**
- Crea un archivo de 100MB lleno de ceros
- Inicializa el superbloque
- Crea la tabla de i-nodos vacía
- Inicializa el mapa de bits (marcando bloques de metadata como ocupados)
- Crea el directorio raíz vacío

### 2. Copiar archivo del sistema real al virtual

```bash
./fsys copy -rv <archivo_origen> <nombre_destino> <disco_virtual.disc>
```

**Ejemplo:**
```bash
./fsys copy -rv cancion.mp3 mi_cancion.mp3 mi_disco.disc
```

**Qué hace:**
- Lee el archivo `cancion.mp3` del sistema real
- Busca bloques libres en el mapa de bits
- Divide el archivo en bloques de 1KB
- Escribe cada bloque en la zona de datos
- Crea un nuevo i-nodo con los punteros a los bloques
- Agrega entrada en el directorio raíz: `[mi_cancion.mp3 -> i-nodo #X]`

---

### 3. Copiar archivo del virtual al sistema real

```bash
./fsys copy -vr <archivo_en_disco> <nombre_salida> <disco_virtual.disc>
```

**Ejemplo:**
```bash
./fsys copy -vr mi_cancion.mp3 cancion_recuperada.mp3 mi_disco.disc
```

**Qué hace:**
- Busca `mi_cancion.mp3` en el directorio raíz
- Obtiene su número de i-nodo
- Lee el i-nodo y sigue los punteros (directos/indirectos)
- Lee exactamente los bytes indicados en el atributo "tamaño"
- Escribe el archivo en el sistema real

**⚠️ Importante:** El archivo recuperado será idéntico al original (sin corrupción).

---

### 4. Listar archivos en el disco virtual

```bash
./fsys listar <disco_virtual.disc>
```

**Ejemplo:**
```bash
./fsys listar mi_disco.disc
```

**Salida esperada:**
```
-rw-r--r--  4500 KB  mi_cancion.mp3
-rw-r--r--  1200 KB  documento.txt
-rw-r--r--   800 KB  imagen.jpg
```

**Qué hace:**
- Lee el directorio raíz
- Para cada entrada, lee su i-nodo
- Muestra permisos, tamaño y nombre

---

### 5. Eliminar archivo del disco virtual

```bash
./fsys borrar <archivo> <disco_virtual.disc>
```

**Ejemplo:**
```bash
./fsys borrar mi_cancion.mp3 mi_disco.disc
```

**Qué hace:**
- Busca el archivo en el directorio raíz
- Lee su i-nodo
- Libera todos los bloques de datos (los marca como libres en el mapa de bits)
- Libera el i-nodo
- Elimina la entrada del directorio raíz

---

## 💻 Compilación y Ejecución

### Requisitos
- Compilador de C/C++ (GCC o Clang)
- Sistema operativo Unix-like (Linux, macOS, WSL en Windows)

### Compilar

```bash
make
```

O manualmente:
```bash
gcc -o fsys main.c file_system.c inode.c bitmap.c directory.c -Wall
```

### Ejecutar

```bash
./fsys <comando> [opciones]
```

---

## 🔍 Detalles de Implementación

### Manejo de Archivos Grandes

Cuando un archivo excede los 10 bloques directos:

1. **10 KB - 266 KB:** Usa el bloque indirecto simple
   - El i-nodo apunta a un bloque que contiene 256 punteros
   - Cada puntero apunta a un bloque de datos

2. **266 KB - 64.26 MB:** Usa el bloque indirecto doble
   - El i-nodo apunta a un bloque con 256 punteros
   - Cada puntero apunta a OTRO bloque con 256 punteros
   - Cada uno de esos apunta a bloques de datos

### Mapa de Bits

- Cada bit representa un bloque del disco
- **1** = bloque ocupado
- **0** = bloque libre
- Para encontrar espacio libre, se escanea el mapa bit por bit
- Se optimiza leyendo palabras completas (32 o 64 bits a la vez)

### Entradas de Directorio

Cada entrada en el directorio raíz contiene:
```c
struct directory_entry {
    char name[256];      // Nombre del archivo
    uint32_t inode_num;  // Número de i-nodo
};
```

### Prevención de Corrupción

- Al copiar archivos, se respetan los límites exactos de bytes
- El último bloque puede tener "padding" (relleno con ceros)
- El atributo "tamaño" en el i-nodo indica los bytes reales
- Al extraer, solo se leen los bytes válidos (ignorando el padding)

---

## 📊 Ejemplo de Uso Completo

```bash
# 1. Crear disco virtual de 100MB
./fsys format -t 100 test.disc

# 2. Copiar un archivo al disco
./fsys copy -rv documento.pdf archivo1.pdf test.disc

# 3. Copiar otro archivo
./fsys copy -rv foto.jpg imagen.jpg test.disc

# 4. Listar contenido del disco
./fsys listar test.disc
# Salida:
# -rw-r--r--  2500 KB  archivo1.pdf
# -rw-r--r--  1800 KB  imagen.jpg

# 5. Recuperar un archivo
./fsys copy -vr archivo1.pdf documento_recuperado.pdf test.disc

# 6. Verificar que son idénticos
diff documento.pdf documento_recuperado.pdf
# (no debe mostrar diferencias)

# 7. Eliminar un archivo
./fsys borrar imagen.jpg test.disc

# 8. Listar nuevamente
./fsys listar test.disc
# Salida:
# -rw-r--r--  2500 KB  archivo1.pdf
```

---

## 🧪 Consideraciones de Pruebas

### Casos de Prueba Sugeridos

1. **Archivos pequeños** (< 10 KB): Solo usan punteros directos
2. **Archivos medianos** (10 KB - 256 KB): Usan indirección simple
3. **Archivos grandes** (> 256 KB): Usan indirección doble
4. **Llenar el disco:** Copiar archivos hasta que no haya espacio libre
5. **Eliminar y reutilizar:** Borrar archivos y verificar que el espacio se libera
6. **Archivos binarios:** Copiar ejecutables, imágenes, audio (verificar que no se corrompan)
7. **Archivos de texto:** Verificar que el contenido sea legible tras la recuperación

### Validación de Integridad

Para verificar que un archivo no se corrompió:
```bash
# Generar checksum del original
md5sum documento.pdf > original.md5

# Copiar al disco virtual
./fsys copy -rv documento.pdf doc.pdf test.disc

# Recuperar del disco
./fsys copy -vr doc.pdf recuperado.pdf test.disc

# Generar checksum del recuperado
md5sum recuperado.pdf > recuperado.md5

# Comparar
diff original.md5 recuperado.md5
```

---

## 📚 Conceptos Teóricos Aplicados

Este proyecto demuestra los siguientes conceptos de Sistemas Operativos:

- ✅ **Abstracción de almacenamiento:** Disco físico → Archivo contenedor
- ✅ **Gestión de bloques:** División del espacio en unidades de 1KB
- ✅ **I-nodos:** Separación de metadatos y punteros a datos
- ✅ **Redireccionamiento múltiple:** Directo, simple indirecto, doble indirecto
- ✅ **Mapa de bits:** Gestión eficiente de espacio libre
- ✅ **Directorios:** Estructura de nombres y referencias a i-nodos
- ✅ **Operaciones de archivos:** Crear, leer, escribir, eliminar
- ✅ **Persistencia:** Información sobrevive al cierre del programa

---

## 🐛 Problemas Conocidos y Limitaciones

- **No soporta subdirectorios:** Solo existe el directorio raíz
- **No hay journaling:** Si el programa se interrumpe durante una operación, el disco puede quedar inconsistente
- **Tamaño máximo de nombre:** 255 caracteres
- **No hay permisos avanzados:** Solo lectura/escritura básica
- **Desfragmentación:** No implementada (los archivos pueden quedar dispersos)

---

