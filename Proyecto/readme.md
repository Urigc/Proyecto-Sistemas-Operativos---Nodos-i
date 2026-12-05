# 🧪 Guía de Pruebas — Proyecto VFS con Nodos-i

Pasos para compilar y verificar todos los criterios de la rúbrica antes de la revisión presencial.

## 1. Compilar

```bash
make clean && make
```

Debe compilar sin errores ni warnings y generar `./vfs`.

---

## 2. Formatear y anotar bloques iniciales

```bash
./vfs formatear sistema.vfs 8
./vfs listar sistema.vfs
```

> **Nota:** Anota el número de **Bloques libres/totales** que sale al inicio (`8176 / 8176` en un disco de 8 MB). Al final, cuando borres todo, debe regresar exactamente a ese mismo número.

Prueba también que pida confirmación si el disco ya existe (presiona `n`) y que `-f` lo sobrescriba directo:

```bash
./vfs formatear sistema.vfs 8
./vfs formatear sistema.vfs 8 -f
```

---

## 3. Probar los 3 niveles de indirección (`<= 10 KB`, `~50 KB`, `>= 500 KB`)

```bash
# Generar los 3 archivos de prueba
dd if=/dev/urandom of=pequeno.bin bs=1024 count=8     # 8 KB   -> Directos (0 bloques índice)
dd if=/dev/urandom of=mediano.bin bs=1024 count=50    # 50 KB  -> Indirecto simple (1 bloque índice)
dd if=/dev/urandom of=grande.bin bs=1024 count=600    # 600 KB -> Indirecto doble (3 bloques índice: 1 L1 + 2 L2)

# Meterlos al disco virtual
./vfs copiar rv sistema.vfs pequeno.bin peq.bin
./vfs copiar rv sistema.vfs mediano.bin med.bin
./vfs copiar rv sistema.vfs grande.bin gra.bin

# Verificar tabla de bloques de datos vs bloques de índices
./vfs listar sistema.vfs
```

En `listar` debes ver:

- `peq.bin`: `8` bloques de datos, `0` bloques de índices
- `med.bin`: `50` bloques de datos, `1` bloque de índices
- `gra.bin`: `600` bloques de datos, `3` bloques de índices

---

## 4. Sacar los archivos y validar `sha256sum`

```bash
./vfs copiar vr sistema.vfs peq.bin peq_out.bin
./vfs copiar vr sistema.vfs med.bin med_out.bin
./vfs copiar vr sistema.vfs gra.bin gra_out.bin

# En Linux / WSL:
sha256sum pequeno.bin peq_out.bin mediano.bin med_out.bin grande.bin gra_out.bin

# En macOS:
# shasum -a 256 pequeno.bin peq_out.bin mediano.bin med_out.bin grande.bin gra_out.bin
```

Cada par (`original` y `_out`) debe dar exactamente el mismo hash.

---

## 5. Borrar todo y confirmar que no haya fugas de bloques

```bash
./vfs borrar sistema.vfs peq.bin
./vfs borrar sistema.vfs med.bin
./vfs borrar sistema.vfs gra.bin

./vfs listar sistema.vfs
```

Confirma que:

1. `Nodos-i libres/totales` regrese a `128 / 128`.
2. `Bloques libres/totales` regrese a `8176 / 8176` (sin ningún bloque fugado).
3. Vuelve a copiar `grande.bin` para verificar reutilización de espacio:
   ```bash
   ./vfs copiar rv sistema.vfs grande.bin gra_reuso.bin
   ./vfs borrar sistema.vfs gra_reuso.bin
   ```

---

## 6. Limpiar archivos temporales antes de entregar

```bash
rm -f *.bin
make clean
```
