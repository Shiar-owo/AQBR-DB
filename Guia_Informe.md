# Guía Detallada para el Informe del Sistema AQBR-DB

## Estructura del Documento PDF

El informe debe ser un único archivo PDF con las siguientes secciones:

1. Portada (título, universidad, autor, fecha)
2. Índice
3. Gestor de Almacenamiento y Páginas
4. Buffer Pool Manager
5. Estructuras de Indexación (B+ Tree)
6. Procesamiento de Consultas (Pipeline SQL + Volcano)
7. Resultados y Benchmarks (opcional pero recomendado)

---

## 1. PORTADA

### Contenido
- Título: "Sistema AQBR-DB — Manual del Sistema"
- Subtítulo: "Gestor de Base de Datos Educacional con Buffer Adaptativo"
- Universidad: Universidad Nacional de San Agustín
- Curso: (el que corresponda)
- Autor(es)
- Fecha

### Cómo generarla en LaTeX
```latex
\title{\textbf{AQBR-DB}\\Sistema de Base de Datos Educacional\\[1cm]\large Manual del Sistema}
\author{Universidad Nacional de San Agustín}
\date{\today}
\maketitle
```

---

## 2. GESTOR DE ALMACENAMIENTO Y PÁGINAS

### 2.1 Qué explicar

#### DiskManager (`src/io/disk_access.cpp`)
- Es la capa más baja del sistema.
- Abre un archivo binario en la ruta especificada.
- Tamaño de página fijo: **4096 bytes** (definido en `types.hpp`).
- Operaciones: `readAt(offset, buffer, size)` y `writeAt(offset, buffer, size)`.
- El archivo crece en múltiplos de 4 KB: cada `allocatePage()` agrega una página al final.

#### DataPage (`include/AQBR-DB/io/data_page.hpp`)
- Representa una página en memoria como un `std::vector<char>` de 4096 bytes.
- **PageMeta** (16 bytes al inicio):
  - `pageId` (4 B) — identificador único de página
  - `freeSpaceEnd` (2 B) — offset donde termina el espacio ocupado
  - `slotCount` (2 B) — número total de slots
  - `freeSlotCount` (2 B) — slots libres
  - `_pad` (6 B) — relleno
- **Slot Directory**: arreglo de `SlotDescriptor` de 4 bytes c/u: `offset` (2 B) + `length` (2 B). Apunta a los datos reales dentro de la página.
- **Layout de página**:
```
[PageMeta 16B] [SlotDesc0 4B] [SlotDesc1 4B] ... [SlotDescN 4B] [libre] [DatosSlotN] ... [DatosSlot0]
```
- Métodos:
  - `insert(data, length)` — busca slot libre o agrega uno nuevo, copia datos al final del área de datos
  - `read(slotId, outLen)` — devuelve puntero a los datos del slot solicitado
  - `remove(slotId)` — marca slot como eliminado (offset=0, length=0), incrementa `freeSlotCount`
  - `compact()` — reacomoda todos los slots activos al inicio, elimina huecos
  - `freeSpace()` — espacio disponible para nuevos inserts
  - `canFit(length)` — verifica si cabe un registro de tamaño `length`

#### StorageEngine (`src/io/storage_engine.cpp`)
- Interfaz de alto nivel que usa DiskAccess internamente.
- `readPage(pageId)` → calcula offset = pageId × 4096, lee 4 KB del archivo, construye `DataPage::fromBytes()`
- `writePage(pageId, page)` → serializa la página a 4 KB con `toBytes()`, escribe en disco
- `allocatePage()` → `pageCount()` es la nueva ID, crea `DataPage` vacía y la escribe al final del archivo
- `pageCount()` → `fileSize() / 4096`

### 2.2 Evidencia demostrativa

Ejecutar estos comandos y capturar la salida:

```bash
# 1. Crear directorio limpio
rm -rf /tmp/evidencia_almacenamiento && mkdir -p /tmp/evidencia_almacenamiento
cd /tmp/evidencia_almacenamiento

# 2. Mostrar que está vacío
echo "=== Antes de crear tabla ==="
ls -la

# 3. Crear tabla (esto genera _catalog.txt y t.db)
/home/alexowo/UNSA/Proyectos/AQBR_DB/build/AQBR-DB_cli sql "CREATE TABLE t (id INT, nombre INT, edad INT);"

echo "=== Después de CREATE TABLE ==="
ls -la

# 4. Insertar filas
/home/alexowo/UNSA/Proyectos/AQBR_DB/build/AQBR-DB_cli sql "INSERT INTO t VALUES (1, 100, 20);"
/home/alexowo/UNSA/Proyectos/AQBR_DB/build/AQBR-DB_cli sql "INSERT INTO t VALUES (2, 101, 25);"
/home/alexowo/UNSA/Proyectos/AQBR_DB/build/AQBR-DB_cli sql "INSERT INTO t VALUES (3, 102, 30);"

echo "=== Después de INSERT (3 filas) ==="
ls -la
hexdump -C t.db | head -20
```

**Explicar en el informe:**
- `_catalog.txt` (6 bytes): guarda `t a b c` — nombre de tabla y sus columnas
- `t.db` (4096 bytes = 1 página): datos de la tabla, siempre múltiplo de 4 KB
- `t.idx` (0 bytes): archivo de índice, vacío hasta que se cree un índice
- Cada INSERT agrega un slot dentro de la misma página (no crece el archivo hasta llenar la página)
- Mostrar el hexdump señalando: `PageMeta` (primeros 16 bytes), slot directory, datos

### 2.3 Fragmentos de código para incluir

```cpp
// types.hpp — constante de tamaño de página
static constexpr size_t kPageSize = 4096;
```

```cpp
// data_page.hpp — estructura de metadatos
struct PageMeta {
    core::PageId pageId;
    core::Offset freeSpaceEnd;
    core::SlotId slotCount;
    core::SlotId freeSlotCount;
    uint8_t _pad[6];
};

struct SlotDescriptor {
    core::Offset offset;
    core::Offset length;
};
```

```cpp
// storage_engine.cpp — lectura de página
DataPage StorageEngine::readPage(core::PageId pageId) const {
    char buffer[core::kPageSize];
    m_access->readAt(
        static_cast<uint64_t>(pageId) * core::kPageSize,
        buffer, core::kPageSize);
    return DataPage::fromBytes(buffer);
}
```

---

## 3. BUFFER POOL MANAGER

### 3.1 Qué explicar

#### PagePool (`include/AQBR-DB/cache/page_pool.hpp`)
- Arreglo de `BufferSlot` (frames) en memoria.
- `BufferSlot` contiene: `DataPage page`, `PageId pageId`, `int pinCount`, `bool isDirty`.
- **Tabla de páginas**: `unordered_map<PageId, FrameId>` — mapea pageId → frameId.
- **fetchPage(pageId)** — algoritmo central:
  1. Buscar pageId en `m_pageTable`
  2. Si está (HIT): `m_cacheHits++`, llamar `m_policy->pageAccess(frameId)`, devolver página
  3. Si no está (MISS): `m_cacheMisses++`
     - Buscar frame libre con `findFreeFrame()`
     - Si no hay libre, `findVictimFrame()` → `m_policy->chooseVictim()` → `evictFrame()`
     - Cargar página de disco: `slot.page = m_disk->readPage(pageId)`
     - Registrar en `m_pageTable`, llamar `m_policy->pageAccess(frameId)`
- **unpinPage(pageId, dirty)**: decrementa pinCount, si llega a 0 → `m_policy->frameAdded(frameId)` (disponible para reemplazo)
- **newPage(outPageId)**: allocar en disco + cargar en pool
- **Evicción**: `chooseVictim()` → política de reemplazo decide qué frame desalojar → si dirty, escribir a disco → borrar de pageTable

#### Interfaz ReplacementPolicy (`include/AQBR-DB/cache/replacement_policy.hpp`)
```cpp
class ReplacementPolicy {
public:
    virtual ~ReplacementPolicy() = default;
    virtual void pageAccess(core::FrameId frameId) = 0;
    virtual core::FrameId chooseVictim() = 0;
    virtual void frameAdded(core::FrameId frameId) = 0;
    virtual void frameRemoved(core::FrameId frameId) = 0;
    virtual std::string name() const = 0;
};
```

**Ciclo de vida de un frame:**
```
1. fetchPage() → miss → frame libre o víctima → pageAccess(fid)   [pin=1]
2. Cliente usa la página...
3. unpinPage() → pinCount-- → si pinCount==0 → frameAdded(fid)     [disponible]
4. chooseVictim() → selecciona frame disponible → lo desaloja
```

#### LRU (`src/cache/lru_evictor.cpp`)
- **Estructura**: `unordered_map<FrameId, uint64_t> m_timestamps` + `unordered_set<FrameId> m_pinned`
- **pageAccess(fid)**: marca como pinned, elimina timestamp anterior (para que no sea víctima mientras está en uso)
- **frameAdded(fid)**: asigna `m_clock++` como timestamp (LRU: el más reciente)
- **chooseVictim()**: recorre todos los timestamps, encuentra el de menor valor (menos reciente), lo elimina
- **Limitación**: "thrashing" en scans secuenciales — cada página nueva desaloja la siguiente que se va a leer

#### FIFO (`src/cache/fifo_evictor.cpp`)
- **Estructura**: `deque<FrameId> m_queue` + `unordered_set<FrameId> m_pinned`
- **pageAccess(fid)**: marca pinned, si está en cola lo remueve temporalmente
- **frameAdded(fid)**: agrega al final de la cola
- **chooseVictim()**: saca el frente de la cola (el más antiguo)
- **Limitación**: no considera frecuencia de acceso, solo orden de llegada

#### CLOCK (`src/cache/clock_evictor.cpp`)
- **Estructura**: `vector<FrameId> m_buffer` (circular), `unordered_map<FrameId, bool> m_refBits`, `size_t m_hand`
- **pageAccess(fid)**: setea `m_refBits[fid] = true` (segunda oportunidad)
- **frameAdded(fid)**: agrega al buffer, refBit = false
- **chooseVictim()**: avanza `m_hand`, si refBit=true → lo limpia y avanza (segunda oportunidad), si refBit=false → lo elige
- **Ventaja**: evita desalojar páginas accedidas recientemente sin el overhead de LRU

#### AQBR (`src/cache/aqbr_evictor.cpp`)
- **Fórmula de prioridad**: `P(f) = α·recencia + β·frecuencia + γ·secuencial`
  - α=0.3, β=0.3, γ=0.4 (por defecto)
- **recencyScore**: `1 / (currentTime - lastAccess + 1)` — mayor puntaje si se accedió hace poco
- **frequencyScore**: `count / (1 + count)` — auto-normalizante, asintóticamente tiende a 1 sin saturar
- **sequentialScore**: cuenta cuántos vecinos (frameId-1 y frameId+1) están en la ventana de últimos 20 accesos → /2
- **chooseVictim()**: muestrea hasta 50 frames pinned=false, calcula prioridad de cada uno, elige el de menor prioridad. Si encuentra prioridad < 0.05, corta (suficientemente baja).
- **Ventaja**: detecta patrones de acceso secuencial (looping) que LRU/FIFO/CLOCK no capturan

### 3.2 Evidencia demostrativa

```bash
# Los tests de buffer manager verifican el funcionamiento
cd /home/alexowo/UNSA/Proyectos/AQBR_DB/build
./tests/test_buffer_manager --gtest_filter="LRUReplacerTest.*" --gtest_output=xml
```

**Explicar en el informe:**
- El test `PinNoEsVictima` prueba que una página pinnada no puede ser víctima:
  ```cpp
  LRUEvictor evictor(3);
  evictor.frameAdded(0);  // frame 0 disponible
  evictor.frameAdded(1);  // frame 1 disponible
  evictor.pageAccess(0);  // pin frame 0
  EXPECT_EQ(evictor.chooseVictim(), 1);  // frame 1 es víctima, no 0
  ```
- Ejecutar el benchmark para mostrar comparación:
  ```bash
  /home/alexowo/UNSA/Proyectos/AQBR_DB/build/aqbrdb_bench_aqbr > results/aqbr_raw.csv
  ```
  Esto genera el CSV crudo en `results/aqbr_raw.csv`. Luego ejecutar:
  ```bash
  python3 scripts/aggregate_results.py
  ```
  para generar todos los CSV derivados en `results/`.

### 3.3 Fragmentos de código para incluir

```cpp
// LRU — elegir víctima
core::FrameId LRUEvictor::chooseVictim() {
    uint64_t minTime = std::numeric_limits<uint64_t>::max();
    core::FrameId victim = core::kInvalidFrameId;
    for (const auto& entry : m_timestamps) {
        if (m_pinned.find(entry.first) == m_pinned.end()
            && entry.second < minTime) {
            minTime = entry.second;
            victim = entry.first;
        }
    }
    if (victim != core::kInvalidFrameId)
        m_timestamps.erase(victim);
    return victim;
}
```

```cpp
// CLOCK — elegir víctima con segunda oportunidad
core::FrameId ClockEvictor::chooseVictim() {
    while (/* hay frames */) {
        if (m_hand >= m_buffer.size()) m_hand = 0;
        FrameId fid = m_buffer[m_hand];
        if (m_pinned.count(fid)) { m_hand++; continue; }
        if (m_refBits[fid]) {
            m_refBits[fid] = false;  // segunda oportunidad
            m_hand++;
        } else {
            // elegir víctima
            return fid;
        }
    }
}
```

```cpp
// AQBR — fórmula de prioridad
double AQBREvictor::calculatePriority(core::FrameId frameId) {
    auto& stat = m_stats[frameId];
    double rec = 1.0 / (m_clock - stat.lastAccessTime + 1);
    double freq = static_cast<double>(stat.accessCount) / (1.0 + stat.accessCount);
    double seq = sequentialScore(frameId);
    return m_alpha * rec + m_beta * freq + m_gamma * seq;
}
```

---

## 4. ESTRUCTURAS DE INDEXACIÓN (B+ TREE)

### 4.1 Qué explicar

#### Arquitectura General
- Cada nodo del árbol se almacena en **una página de 4 KB** del PagePool.
- Página 0 = **cabecera** (`BTreeHeader`): magic number, versión, altura del árbol, PageId de la raíz.
- La página 0 se lee al abrir el índice (`loadHeader()`) y se escribe al modificar la estructura (`writeHeader()`).

#### Nodos Hoja (`BTreeLeaf`)
```cpp
struct BTreeLeaf {
    uint32_t magic;           // 0x44425849 "DBXI"
    bool isLeaf;              // true
    uint16_t size;            // número de entradas ocupadas
    core::PageId next;        // página de la siguiente hoja (lista enlazada)
    IndexEntry entries[31];   // hasta 31 pares (key, RecordAddr)
};
```
- Cada `IndexEntry` = `{ int32_t key, RecordAddr rid }`.
- Las hojas están enlazadas por `next` para permitir **range scan** sin recurrir a nodos internos.

#### Nodos Internos (`BTreeInternal`)
```cpp
struct BTreeInternal {
    uint32_t magic;              // 0x44425849
    bool isLeaf;                 // false
    uint16_t size;               // número de claves
    core::PageId children[64];   // punteros a hijos (size+1 hijos)
    int32_t keys[63];            // claves separadoras
};
```

#### Operación de Inserción (`insert(key, rid)`)
1. Si el árbol está vacío: crear hoja raíz, insertar la entrada.
2. Buscar hoja destino: `findLeafPage(key)` — bajar recursivamente desde raíz comparando claves.
3. Insertar en hoja ordenadamente.
4. Si la hoja está llena (31 entradas):
   - Crear una nueva hoja (mitad derecha).
   - Distribuir las 32 entradas (31 viejas + 1 nueva) entre las dos hojas.
   - Promover la primera clave de la hoja derecha al padre.
5. Si el padre está lleno: split recursivo similar.
6. Si la raíz se parte: crear nueva raíz interna, incrementar altura.

#### Operación de Búsqueda (`search(key)`)
1. `findLeafPage(key)`: recorrer desde raíz, en cada nodo interno buscar el hijo correcto.
2. En la hoja, buscar linealmente la clave.
3. Devolver `RecordAddr` si existe, `nullopt` si no.

#### Operación de Rango (`rangeScan(startKey, endKey)`)
1. `findLeafPage(startKey)` para encontrar la primera hoja relevante.
2. Recorrer hojas mediante `next`, recolectando entradas en el rango.
3. Detenerse cuando la última clave de la hoja supere `endKey`.

#### Integración con SQL
- **CREATE INDEX ON table (col)**:
  1. Catalog crea un `BTreeIndex` apuntando al archivo `.idx`.
  2. Recorre todas las páginas de la tabla insertando cada par (valor_col, RecordAddr) en el B+ Tree.
- **SELECT con WHERE**:
  - Si hay índice en la columna, `IndexProbe` usa `search()` (para EQ) o `rangeScan()` (para >=, <=, >, <).
  - Esto evita el `TableWalker` completo (lectura secuencial de todas las páginas).

### 4.2 Evidencia demostrativa

```bash
# 1. Crear tabla con datos
rm -rf /tmp/evidencia_indice && mkdir -p /tmp/evidencia_indice
cd /tmp/evidencia_indice

/home/alexowo/UNSA/Proyectos/AQBR_DB/build/AQBR-DB_cli sql "CREATE TABLE productos (id INT, precio INT);"
/home/alexowo/UNSA/Proyectos/AQBR_DB/build/AQBR-DB_cli sql "INSERT INTO productos VALUES (1, 100);"
/home/alexowo/UNSA/Proyectos/AQBR_DB/build/AQBR-DB_cli sql "INSERT INTO productos VALUES (2, 200);"
/home/alexowo/UNSA/Proyectos/AQBR_DB/build/AQBR-DB_cli sql "INSERT INTO productos VALUES (3, 150);"

echo "=== Antes del índice ==="
ls -la
echo "t.idx está vacío (0 bytes)"

# 2. Crear índice
/home/alexowo/UNSA/Proyectos/AQBR_DB/build/AQBR-DB_cli sql "CREATE INDEX ON productos (precio);"

echo "=== Después del índice ==="
ls -la
echo "t.idx ahora tiene datos (4 KB = página cabecera + nodo hoja)"
hexdump -C t.idx | head -20

# 3. Probar SELECT con índice (el planificador usa IndexProbe automáticamente)
/home/alexowo/UNSA/Proyectos/AQBR_DB/build/AQBR-DB_cli sql "SELECT * FROM productos WHERE precio >= 150;"
```

**Explicar en el informe:**
- `t.idx` antes del CREATE INDEX: 0 bytes.
- `t.idx` después: 4096 bytes (página 0 = cabecera, páginas 1+ = nodos del B+ Tree).
- Mostrar el hexdump de `t.idx` señalando el magic `44 42 58 49` ("DBXI") en la cabecera.
- La búsqueda por `WHERE precio >= 150` usa `rangeScan(150, INT_MAX)` en vez de TableWalker.

### 4.3 Fragmentos de código para incluir

```cpp
// Búsqueda puntual
std::optional<RecordAddr> BTreeIndex::search(int32_t key) const {
    PageId leafPid = findLeafPage(key);
    BTreeLeaf leaf = readLeaf(leafPid);
    for (uint16_t i = 0; i < leaf.size; ++i)
        if (leaf.entries[i].key == key)
            return leaf.entries[i].rid;
    return std::nullopt;
}
```

```cpp
// Range scan
std::vector<RecordAddr> BTreeIndex::rangeScan(int32_t start, int32_t end) const {
    std::vector<RecordAddr> results;
    PageId current = findLeafPage(start);
    while (current != kInvalidPageId) {
        BTreeLeaf leaf = readLeaf(current);
        for (uint16_t i = 0; i < leaf.size; ++i)
            if (leaf.entries[i].key >= start && leaf.entries[i].key <= end)
                results.push_back(leaf.entries[i].rid);
        if (leaf.size > 0 && leaf.entries[leaf.size-1].key >= end) break;
        current = leaf.next;
    }
    return results;
}
```

```cpp
// Split de hoja (cuando está llena)
IndexEntry all[kMaxLeafSlots + 1];
std::memcpy(all, node.entries, node.size * sizeof(IndexEntry));
all[node.size] = {key, rid};
// ordenar, dividir en dos mitades, crear nueva hoja derecha
// ... (ver implementación completa en btree_index.cpp)
```

---

## 5. PROCESAMIENTO DE CONSULTAS (PIPELINE)

### 5.1 Qué explicar

#### Pipeline General
```
SQL string  ──[Lexer]──►  Tokens  ──[Parser]──►  AST (Statement)
    │
    ▼
PlanBuilder ──► Árbol de operadores Volcano
    │
    ▼
open() → next()* → close()  ──► Filas resultado
```

#### Lexer (`src/sql/lexer.cpp`)
- **Función**: convertir string SQL en secuencia de tokens.
- **28 palabras clave** reconocidas: `CREATE`, `TABLE`, `INSERT`, `INTO`, `VALUES`, `SELECT`, `FROM`, `WHERE`, `ORDER`, `BY`, `SET`, `AND`, `OR`, `NOT`, `IN`, `ON`, `JOIN`, `INDEX`, `DROP`, `DELETE`, `UPDATE`, `INT`, `AS`, `DISTINCT`, `ALL`, `TRUE`, `FALSE`, `NULL`.
- **Identificadores**: secuencia de letras/dígitos/guion bajo que no es palabra clave.
- **Literales**: enteros (`123`), strings (`'texto'`).
- **Operadores**: `=`, `<`, `>`, `<=`, `>=`, `<>`, `! =`, `+`, `-`, `,`, `(`, `)`, `;`, `.`, `*`.
- **Comentarios**: `-- hasta fin de línea`.
- **Token** = `{ type, text, line, column }`.

#### Parser (`src/sql/parser.cpp`)
- **Descendente recursivo**: cada método `parseX()` corresponde a una construcción sintáctica.
- `parseStatement()` analiza el primer token y deriva al método correspondiente:

| Primer token | Método |
|---|---|
| `CREATE` | `parseCreate()` → distingue `TABLE` vs `INDEX` |
| `INSERT` | `parseInsert()` |
| `SELECT` | `parseSelect()` |
| `DROP` | `parseDrop()` |
| `DELETE` | `parseDelete()` |
| `UPDATE` | `parseUpdate()` |

- **Estructuras AST** (variante):

| Sentencia | Estructura | Campos |
|---|---|---|
| CREATE TABLE | `CreateTableStmt` | `tableName`, `columns[]` |
| CREATE INDEX | `CreateIndexStmt` | `tableName`, `columnName` |
| DROP TABLE | `DropTableStmt` | `tableName` |
| INSERT | `InsertStmt` | `tableName`, `values[]` |
| SELECT | `SelectStmt` | `allColumns`, `columns[]`, `tables[]`, `conditions[]`, `orderByColumn`, `orderAsc` |
| DELETE | `DeleteStmt` | `tableName`, `conditions[]` |
| UPDATE | `UpdateStmt` | `tableName`, `setColumn`, `setValue`, `conditions[]` |

- **WhereCondition**: `{ leftTable, leftColumn, op, isValue, value, rightTable, rightColumn }`
  - Soporta: `col >= 21` (comparación con valor) y `t1.col = t2.col` (para JOIN).

#### PlanBuilder (`src/sql/plan_builder.cpp`)
- Traduce cada AST a un árbol de operadores físicos Volcano.
- **`executeCreateTable`**: registra en Catalog, crea archivo .db, página 0.
- **`executeInsert`**: busca página con espacio, `DataPage::insert()`, si no cabe → nueva página.
- **`executeSelect`**: construye pipeline según la consulta:

| Consulta | Pipeline |
|---|---|
| `SELECT * FROM t` | `TableWalker(t)` |
| `SELECT a, b FROM t` | `TableWalker(t)` → `ColumnPicker([a,b])` |
| `SELECT * FROM t WHERE cond` | `TableWalker(t)` → `FilterStep(cond)` |
| `SELECT * FROM t ORDER BY c` | `TableWalker(t)` → `CachedTablePlan(c)` (carga todo en vector, ordena, itera) |
| `SELECT * FROM t1 JOIN t2 ON c1 = c2` | `TableWalker(t1)` → `TableWalker(t2)` → `JoinMatcher(c1, c2)` |
| `SELECT * FROM t WHERE col >= v` (con índice) | `IndexProbe(t, col, v)` → `TableWalker` parcial (solo las páginas con hits) |

- **`executeDelete`**: recorre tabla, para cada fila que cumple condición, `DataPage::remove()`.
- **`executeUpdate`**: recorre tabla, para cada fila que cumple condición, `remove()` + `insert()` con nuevo valor.
- **`executeCreateIndex`**: crea `BTreeIndex`, itera todas las filas de la tabla, `insert(key, rid)` en el árbol.
- **`executeDropTable`**: borra archivos .db, .idx, elimina del Catalog.

#### Operadores Volcano (`include/AQBR-DB/exec/`)

**Interfaz base `QueryStep`:**
```cpp
class QueryStep {
public:
    virtual ~QueryStep() = default;
    virtual void open() = 0;
    virtual std::optional<DataRow> next() = 0;
    virtual void close() = 0;
};
```

**Operadores implementados:**

| Operador | Archivo | Función |
|---|---|---|
| `TableWalker` | `table_walker.hpp` | Itera páginas de una tabla, devuelve filas. `open()` → setup, `next()` → próxima fila, `close()` → cleanup. |
| `FilterStep` | `filter_step.hpp` | Envuelve otro operador. `next()` pide fila al hijo, la filtra por condición. |
| `ColumnPicker` | `column_picker.hpp` | Envuelve otro operador. `next()` pide fila al hijo, proyecta solo las columnas indicadas. |
| `CachedTablePlan` | (en plan_builder.cpp) | Envuelve operador, consume todo en `open()`, ordena por columna, luego `next()` devuelve ordenado. |
| `JoinMatcher` | `join_matcher.hpp` | Nested-loop join. Toma dos operadores hijos, para cada fila del izquierdo busca coincidencias en el derecho. |
| `IndexProbe` | `index_probe.hpp` | Usa `BTreeIndex::search()` o `rangeScan()` para encontrar páginas, luego solo lee esas páginas. |

### 5.2 Evidencia demostrativa

Ejecutar UNA sesión completa que demuestre TODO:

```bash
rm -rf /tmp/evidencia_sql && mkdir -p /tmp/evidencia_sql
cd /tmp/evidencia_sql

# Capturar sesión completa en archivo
(
echo "CREATE TABLE estudiantes (id INT, nombre INT, edad INT);"
echo "INSERT INTO estudiantes VALUES (1, 100, 20);"
echo "INSERT INTO estudiantes VALUES (2, 101, 22);"
echo "INSERT INTO estudiantes VALUES (3, 102, 19);"
echo "INSERT INTO estudiantes VALUES (4, 103, 25);"
echo "INSERT INTO estudiantes VALUES (5, 104, 21);"
echo "SELECT * FROM estudiantes;"
echo "SELECT nombre, edad FROM estudiantes WHERE edad >= 21;"
echo "SELECT * FROM estudiantes ORDER BY edad DESC;"
echo "UPDATE estudiantes SET edad = 23 WHERE id = 3;"
echo "SELECT * FROM estudiantes;"
echo "DELETE FROM estudiantes WHERE id = 5;"
echo "SELECT * FROM estudiantes;"
echo "CREATE INDEX ON estudiantes (edad);"
echo "SELECT * FROM estudiantes WHERE edad >= 21;"
echo ""
echo ""
echo "--- JOIN ---"
echo "CREATE TABLE cursos (id INT, nombre INT);"
echo "INSERT INTO cursos VALUES (1, 200);"
echo "INSERT INTO cursos VALUES (2, 201);"
echo "SELECT * FROM estudiantes JOIN cursos ON estudiantes.id = cursos.id;"
echo ""
echo "DROP TABLE estudiantes;"
echo "DROP TABLE cursos;"
) | /home/alexowo/UNSA/Proyectos/AQBR_DB/build/AQBR-DB_cli repl 2>&1
```

**Explicar en el informe cada resultado:**
- CREATE TABLE: muestra "Table created" y los archivos en disco (.db, _catalog.txt)
- INSERT: muestra "1 row inserted" por cada fila
- SELECT *: tabla formateada con bordes `+---+---+---+`
- SELECT WHERE: solo filas que cumplen la condición
- SELECT ORDER BY DESC: filas ordenadas descendente
- UPDATE: "1 rows updated", luego SELECT muestra el cambio
- DELETE: "1 rows deleted", luego SELECT muestra menos filas
- CREATE INDEX: "Index created", el archivo .idx ahora tiene tamaño > 0
- SELECT después del índice: mismo resultado pero usa IndexProbe (más rápido)
- JOIN: combina filas de ambas tablas donde la condición se cumple
- DROP TABLE: elimina archivos, "Table dropped"

### 5.3 Fragmentos de código para incluir

```cpp
// Pipeline completo de ejecución SQL
void ejecutarSQL(const std::string& sql, Catalog* catalog) {
    Lexer lexer(sql);
    Parser parser(lexer.tokenize());
    auto stmt = parser.parseStatement();
    PlanBuilder builder(catalog);
    auto result = builder.execute(stmt);
    if (result.plan) {
        result.plan->open();
        while (auto row = result.plan->next()) {
            // procesar fila
        }
        result.plan->close();
    }
}
```

```cpp
// Interfaz QueryStep (modelo Volcano)
class QueryStep {
public:
    virtual void open() = 0;
    virtual std::optional<DataRow> next() = 0;
    virtual void close() = 0;
};
```

```cpp
// Ejemplo: FilterStep envuelve otro operador y filtra
class FilterStep : public QueryStep {
    std::unique_ptr<QueryStep> m_child;
    WhereCondition m_cond;
public:
    void open() override { m_child->open(); }
    std::optional<DataRow> next() override {
        while (auto row = m_child->next()) {
            if (evaluarCondicion(*row, m_cond))
                return row;
        }
        return std::nullopt;
    }
    void close() override { m_child->close(); }
};
```

---

## 6. RESULTADOS Y BENCHMARKS — ARCHIVOS CSV

Los resultados están disponibles en la carpeta `results/` como archivos CSV listos para usar en tablas y figuras sin necesidad de re-ejecutar los experimentos.

### 6.1 CSV disponibles

| Archivo | Contenido | Filas |
|---|---|---|
| `results/aqbr_raw.csv` | 1,120 corridas individuales (4 algos × 4 buffers × 7 workloads × 10 reps) | 1,121 (con header) |
| `results/aqbr_summary.csv` | Promedios por (algo, workload, buffer_size) con desviación estándar | 112 |
| `results/aqbr_overall.csv` | Promedio global por algoritmo (todos los workloads y buffers) | 4 |
| `results/aqbr_hit_rate_avg.csv` | Matriz hit rate (algo × workload) promediada sobre todos los buffers | 4 × 7 |
| `results/aqbr_hit_rate_buf{50,100,200,500}.csv` | Hit rate por algoritmo y workload para cada tamaño de buffer | 4 × 7 c/u |
| `results/aqbr_time_buf{50,100,200,500}.csv` | Tiempo (μs) por algoritmo y workload para cada buffer | 4 × 7 c/u |
| `results/aqbr_reads_buf{50,100,200,500}.csv` | Lecturas a disco por algoritmo y workload para cada buffer | 4 × 7 c/u |
| `results/aqbr_best_per_workload.csv` | Mejor algoritmo por (workload, buffer_size) según hit rate | 28 |
| `results/aqbr_scan_vs_index.csv` | Comparativa scan secuencial vs IndexProbe con B+ Tree | 15 |

### 6.2 Tabla resumen global (del CSV `aqbr_overall.csv`)

| Algoritmo | Hit Rate (avg) | Tiempo (μs, avg) | Mejor en |
|---|---|---|---|
| **AQBR** | **0.3106** | 19,480 | seq_loop (36.1%), scan_mix (41.7%) |
| CLOCK | 0.2716 | **8,122** | cluster (63.0%) |
| FIFO | 0.2661 | 8,665 | — |
| LRU | 0.2661 | 18,556 | — |

### 6.3 Comparativa con/sin índice (del CSV `aqbr_scan_vs_index.csv`)

```csv
rows,scan_us,index_us,speedup
100,98,15,6.5x
1000,1065,34,31.3x
5000,5126,42,122.0x
10000,15728,49,321.0x
50000,75883,62,1223.9x
```

### 6.4 Incluir los plots

Los plots están en `plots/`:
- `hit_rate_vs_buffer.png` — Hit rate por workload y tamaño de buffer
- `time_vs_buffer.png` — Tiempo de ejecución
- `reads_vs_buffer.png` — Lecturas a disco
- `radar_comparison.png` — Comparativa radar de los 4 algoritmos

### 6.5 Análisis para incluir

- **AQBR domina en workloads con patrón de looping** (seq_loop: 36.1% vs 0.08% del resto). Su componente secuencial detecta que los mismos frames se repiten cíclicamente.
- **CLOCK es el más rápido** (8,122 μs) con buen hit rate general. Ideal para workloads mixtos donde la velocidad importa.
- **LRU y FIFO tienen hit rate idéntico** en estos benchmarks porque los workloads no tienen suficiente localidad temporal reutilizada.
- **AQBR paga un overhead de 2.4× en tiempo** por su muestreo y cálculo de prioridad, pero obtiene hasta 451× mejor hit rate en seq_loop.
- **El índice B+ Tree acelera búsquedas hasta 1,223×** versus escaneo secuencial completo (50,000 filas).

---

## 7. INSTRUCCIONES DE COMPILACIÓN DEL PDF

### Requisitos
- pdflatex instalado
- Los plots PNG en `plots/`

### Compilar
```bash
cd ~/informe_AQBR-DB
pdflatex -interaction=nonstopmode informe.tex
pdflatex -interaction=nonstopmode informe.tex  # segunda pasada
```

### Verificar
```bash
ls -lh informe.pdf
evince informe.pdf
```

---

## LISTA DE VERIFICACIÓN FINAL

- [ ] Portada con título, universidad, autor, fecha
- [ ] Sección 1: DiskManager, DataPage, StorageEngine explicados con fragmentos de código
- [ ] Sección 1: Captura `ls -la` mostrando .db (4KB), .idx, _catalog.txt
- [ ] Sección 1: Hexdump de página mostrando PageMeta + slots
- [ ] Sección 2: PagePool, ReplacementPolicy, 4 algoritmos explicados
- [ ] Sección 2: Fragmentos de LRU, CLOCK, AQBR (fórmula de prioridad)
- [ ] Sección 2: Test de buffer manager funcionando
- [ ] Sección 3: BTreeLeaf, BTreeInternal, inserción con split, search, rangeScan
- [ ] Sección 3: Captura CREATE INDEX + SELECT con índice
- [ ] Sección 3: Hexdump de .idx mostrando magic "DBXI"
- [ ] Sección 4: Pipeline Lexer → Parser → PlanBuilder → Volcano
- [ ] Sección 4: Tabla de sentencias SQL soportadas
- [ ] Sección 4: Captura de sesión REPL completa (CRUD + JOIN + DROP)
- [ ] Sección 4: Fragmento del pipeline completo + interfaz QueryStep
- [ ] Sección 5: Tabla de resultados benchmark
- [ ] Sección 5: 4 plots PNG insertados
- [ ] Sección 5: Captura `ctest` mostrando 70/70 tests
- [ ] El PDF compila sin errores
- [ ] Las imágenes se ven correctamente
