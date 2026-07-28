# Guía Detallada para el Artículo Académico del Sistema AqbrDB

## Estructura del Artículo

12 apartados con rúbrica:
1. **Estructura académica formal** — todos los apartados presentes
2. **Aporte novedoso** — AQBR detallado con fórmula, algoritmo y ejemplo
3. **Experimentos y resultados** — datos desde CSVs en `results/`
4. **Conclusiones** — responden a objetivos, sugieren trabajo futuro

---

## 1. TÍTULO

> **AqbrDB: Un Sistema de Base de Datos Educacional con Política de Reemplazo de Buffer Adaptativa Basada en Recencia, Frecuencia y Secuencialidad**

---

## 2. RESUMEN (200–300 palabras)

Debe contener: contexto → problema (LRU falla en loops secuenciales) → solución (AQBR) → metodología (4 políticas, 7 workloads, pipeline SQL completo) → resultados principales (AQBR: 36.1% hit rate en seq_loop vs 0.08% resto; CLOCK: 8,122 μs más rápido; índice B+ Tree: hasta 1,223× de aceleración) → conclusión.

---

## 3. PALABRAS CLAVE

Base de Datos Educacional; Buffer Pool; Política de Reemplazo Adaptativa; AQBR; B+ Tree; Volcano; Procesamiento de Consultas SQL.

---

## 4. INTRODUCCIÓN (4 párrafos)

1. **Contexto**: BD comerciales muy complejas para enseñanza → AqbrDB como plataforma educativa minimalista pero funcional.
2. **Problema**: El buffer pool y su política de reemplazo impactan críticamente el rendimiento. LRU asume localidad temporal pero falla en escaneos secuenciales repetitivos (looping).
3. **Propuesta**: AQBR (Adaptative based on Recency, Frequency and sequentiality) combina tres métricas en una función de prioridad ponderada. El término de secuencialidad es la novedad principal frente a CLOCK, LRU y FIFO.
4. **Organización**: Sección 2 trabajos relacionados, 3 método propuesto, 4 arquitectura, 5 diseño, 6 implementación, 7 experimentos, 8 discusión, 9 conclusiones.

---

## 5. TRABAJOS RELACIONADOS

### Sistemas educacionales
- **SQLite**: código fuente >100K líneas, difícil de estudiar completo
- **SimpleDB** (Sciore, 2007): Java, diseñado para enseñanza, sin buffer pool configurable
- **MiniBase** (U. Wisconsin): modular pero SQL limitado
- AqbrDB: pipeline SQL completo con 4 políticas de reemplazo intercambiables en caliente

### Políticas de reemplazo
- **LRU** (O'Neil et al., 1993): estándar industrial, asume localidad temporal
- **CLOCK** (Corbato, 1968): aproximación eficiente con bit de referencia y puntero circular
- **FIFO** (Belady, 1966): la más simple, sufre anomalía de Belady
- **ARC** (Megiddo & Modha, 2003): combina LRU y LFU adaptativamente, implementación compleja
- **LIRS** (Jiang & Zhang, 2002): usa distancia entre accesos recientes

### Posicionamiento de AQBR
A diferencia de ARC y LIRS (centrados en frecuencia/recencia), AQBR introduce un término de **secuencialidad** explícito que detecta patrones de acceso cíclico. Esto es relevante en BD educacionales donde los workloads típicos incluyen escaneos completos repetidos sobre tablas pequeñas.

---

## 6. MÉTODO PROPUESTO — AQBR

### 6.1 Motivación

| Política | Problema |
|---|---|
| LRU | Thrashing en scans: cada acceso desaloja la página que se leerá a continuación |
| CLOCK | Solo 1 bit de referencia, no diferencia frecuencia de acceso |
| FIFO | Ignora completamente los patrones de acceso |

En BD educacionales el workload típico incluye loops secuenciales sobre tablas pequeñas (JOINs, aggregates, reportes). Ninguna política clásica captura este patrón.

### 6.2 Formulación Matemática

```
P(f) = α · R(f) + β · F(f) + γ · S(f)
```

| Componente | Fórmula | Rango | Propósito |
|---|---|---|---|
| Recencia R(f) | 1 / (t_actual − t_ultimo + 1) | (0, 1] | Priorizar páginas accedidas recientemente |
| Frecuencia F(f) | count / (1 + count) | [0, 1) | Auto-normalizante, evita saturación |
| Secuencialidad S(f) | vecinos_en_ventana / 2 | [0, 1] | Detectar escaneos secuenciales y loops |

Pesos por defecto: α = 0.3, β = 0.3, γ = 0.4 (γ mayor porque la secuencialidad es el aporte novedoso).

### 6.3 Ventana de Secuencialidad

- `m_accessWindow`: deque con los últimos 20 frameId accedidos
- `sequentialScore(f)`: contar ocurrencias de f−1 y f+1 en la ventana, dividir entre 2
- En un loop perfecto de N frames: S(f) ≈ 1.0 para todos → P(f) ≈ 0.3·R + 0.3·F + 0.4
- El término γ·S domina la prioridad, reteniendo frames del loop activo

### 6.4 Algoritmo chooseVictim

```
chooseVictim():
  best = ∞, victim = invalid, samples = 0
  for each frame in pool:
    if pinned: continue
    p = calculatePriority(frame)
    if p < 0.05: return frame       // corte temprano
    if p < best: best = p, victim = frame
    samples++
    if samples ≥ 50: break           // muestreo parcial
  return victim
```

### 6.5 Ejemplo Numérico

Tres frames A, B, C accedidos en tiempos cercanos, todos con 3 accesos:

| Frame | R(f) | F(f) | S(f) | P(f) |
|---|---|---|---|---|
| A (t=10, vecinos en ventana) | 0.2 | 0.75 | 1.0 | 0.685 |
| B (t=12, sin vecinos) | 0.2 | 0.75 | 0 | 0.285 |
| C (t=14, sin vecinos) | 0.2 | 0.75 | 0 | 0.285 |

El algoritmo elige víctima al de menor prioridad (B o C). A se retiene porque S(f)=1.0 indica que forma parte de un loop secuencial.

### 6.6 Complejidad

| Operación | Costo |
|---|---|
| `pageAccess` | O(1) |
| `chooseVictim` | O(k) con k ≤ 50 |
| `frameAdded` / `frameRemoved` | O(1) |

---

## 7. ARQUITECTURA PROPUESTA

Diagrama de bloques (6 capas):

```
CLI/REPL
  → SQL Pipeline (Lexer → Parser → PlanBuilder)
    → Volcano Operators (TableWalker, FilterStep, ColumnPicker, JoinMatcher, IndexProbe)
      → Catalog + B+ Tree Index + Storage Engine
        → Buffer Pool Manager (PagePool + PageTable)
          → ReplacementPolicy: LRU | FIFO | CLOCK | AQBR
```

Capas descendentes: cada una abstrae a la inferior. Las políticas de reemplazo son intercambiables mediante herencia polimórfica de `ReplacementPolicy`.

---

## 8. DISEÑO DEL SISTEMA

### 8.1 Gestor de Almacenamiento

Páginas de 4096 bytes con `PageMeta` (16 B: pageId, freeSpaceEnd, slotCount, freeSlotCount) + Slot Directory (4 B c/u: offset + length) + datos. Operaciones: insert, read, remove, compact.

### 8.2 Buffer Pool Manager

`PagePool` con `BufferSlot[]` (page, pageId, pinCount, isDirty). Algoritmo `fetchPage`: buscar en pageTable → HIT (pageAccess) o MISS (elegir víctima → leer de disco). `unpinPage` libera para reemplazo.

### 8.3 B+ Tree Index

- **Hojas**: 31 entradas (key + RecordAddr), enlazadas por `next` para range scan
- **Internos**: 63 claves separadoras, 64 punteros a hijos
- **Split**: al llenarse una hoja, se crea una nueva, se distribuyen 16+16 entradas, se promueve clave media al padre
- **Operaciones**: search (O(log n)), rangeScan, insert con split recursivo

### 8.4 Pipeline SQL

Modelo Volcano: `open() → next()* → close()`. Árboles típicos:

| Consulta | Pipeline |
|---|---|
| `SELECT * FROM t` | `TableWalker` |
| `SELECT a,b FROM t WHERE c>v` | `TableWalker → FilterStep → ColumnPicker` |
| `SELECT * FROM t1 JOIN t2 ON k1=k2` | `TableWalker(t1) → TableWalker(t2) → JoinMatcher` |
| `SELECT * FROM t WHERE c=v` (con índice) | `IndexProbe → TableWalker(parcial)` |

Soporta: CREATE TABLE, INSERT, SELECT (WHERE/ORDER BY/JOIN), UPDATE, DELETE, CREATE INDEX, DROP TABLE.

---

## 9. IMPLEMENTACIÓN

### 9.1 Lenguaje y herramientas
- C++17, GCC 13, CMake 3.28
- Google Test (70 pruebas), Google Benchmark
- pandas + matplotlib para agregación y plots

### 9.2 Estructura del proyecto
```
src/
├── cache/    — lru/fifo/clock/aqbr_evictor.cpp + page_pool.cpp
├── io/       — disk_access.cpp, data_page.cpp, storage_engine.cpp
├── sql/      — lexer.cpp, parser.cpp, plan_builder.cpp
├── exec/     — table_walker, filter_step, column_picker, join_matcher, index_probe
├── index/    — btree_index.cpp
├── catalog/  — catalog.cpp
├── repl/     — cli_repl.cpp
├── bench/    — bench_aqbr.cpp, bench_buffer_hit_rate.cpp, bench_scan_vs_index.cpp
```

### 9.3 Fragmentos clave

**Cálculo de prioridad AQBR:**
```cpp
double AQBREvictor::calculatePriority(FrameId fid) {
    auto& s = m_stats[fid];
    double rec = 1.0 / (m_clock - s.lastAccessTime + 1);
    double freq = (double)s.accessCount / (1.0 + s.accessCount);
    double seq = sequentialScore(fid);
    return m_alpha * rec + m_beta * freq + m_gamma * seq;
}
```

**Pipeline Volcano:**
```cpp
auto step = make_unique<TableWalker>(table);
if (!select.columns.empty())
    step = make_unique<ColumnPicker>(move(step), select.columns);
if (!select.conditions.empty())
    step = make_unique<FilterStep>(move(step), select.conditions[0]);
```

---

## 10. EXPERIMENTOS Y RESULTADOS

### 10.1 Datos en CSV (no requieren re-ejecución)

Todos los resultados están en `results/`:

| Archivo | Descripción |
|---|---|
| `results/aqbr_raw.csv` | 1,120 corridas individuales (4 algos × 4 buffers × 7 workloads × 10 reps) |
| `results/aqbr_summary.csv` | Promedios y desviaciones por (algo, workload, buffer) |
| `results/aqbr_overall.csv` | Promedio global por algoritmo |
| `results/aqbr_hit_rate_buf{50,100,200,500}.csv` | Matriz hit rate para cada buffer |
| `results/aqbr_time_buf{50,100,200,500}.csv` | Tiempo (μs) para cada buffer |
| `results/aqbr_scan_vs_index.csv` | Comparativa scan vs IndexProbe |

### 10.2 Configuración experimental

- **Hardware**: (especificar CPU, RAM, disco)
- **Software**: Ubuntu 24.04, GCC 13, CMake 3.28
- **Buffer pool**: 4 tamaños (50, 100, 200, 500 frames ≈ 200 KB – 2 MB)
- **Workloads**: 7 patrones, 1,000 accesos c/u (seq_loop: 5,005), seed fija (42)

### 10.3 Workloads

| Workload | Descripción | Patrón |
|---|---|---|
| `seq` | 0, 1, 2, ..., n-1 | Secuencial puro |
| `rep` | misma página repetida | Alta localidad temporal |
| `mix` | bloques de 50 seq + 1 rand | Mixto |
| `rand` | uniforme aleatorio en [0, 999] | Sin localidad |
| `seq_loop` | 5 scans completos + 5 accesos a página 42 | Looping secuencial |
| `cluster` | 80% en [0,99], 20% en [100, n-100] | Localidad espacial |
| `scan_mix` | seq(200) + rand(10) + seq(200) | Secuencial intercalado |

### 10.4 Hipótesis

- **H1**: AQBR tendrá mejor hit rate que LRU, FIFO y CLOCK en seq_loop y scan_mix.
- **H2**: CLOCK tendrá el menor tiempo de ejecución.
- **H3**: LRU y FIFO tendrán hit rate similar en todos los workloads.

### 10.5 Resultados

#### Tabla 1: Hit Rate por algoritmo y workload (buffer=100)

Datos de `results/aqbr_hit_rate_buf100.csv`:

| Algoritmo | cluster | mix | rand | rep | scan_mix | seq | seq_loop |
|---|---|---|---|---|---|---|---|
| AQBR | **0.6180** | 0.0030 | **0.1010** | 0.9990 | **0.1268** | 0.0000 | **0.0410** |
| CLOCK | **0.6300** | 0.0020 | 0.0580 | 0.9990 | 0.0080 | 0.0000 | 0.0008 |
| FIFO | 0.5190 | 0.0020 | 0.0580 | 0.9990 | 0.0080 | 0.0000 | 0.0008 |
| LRU | 0.5190 | 0.0020 | 0.0580 | 0.9990 | 0.0080 | 0.0000 | 0.0008 |

#### Tabla 2: Tiempo promedio (μs) por algoritmo (buffer=100)

| Algoritmo | cluster | mix | rand | rep | scan_mix | seq | seq_loop |
|---|---|---|---|---|---|---|---|
| AQBR | 6,794 | 17,359 | 16,161 | 842 | 5,458 | 17,729 | 88,750 |
| CLOCK | **2,655** | **3,407** | **4,942** | 502 | **1,221** | **5,347** | 66,150 |
| FIFO | 3,020 | 3,502 | 5,033 | **500** | 1,230 | 5,368 | **66,135** |
| LRU | 5,199 | 13,982 | 12,900 | 835 | 4,475 | 15,451 | 84,194 |

#### Tabla 3: Resumen global (del CSV `results/aqbr_overall.csv`)

| Algoritmo | Avg Hit Rate | Avg Tiempo (μs) | Mejor en |
|---|---|---|---|
| **AQBR** | **0.3106** | 19,480 | seq_loop (36.1%), scan_mix (41.7%) |
| CLOCK | 0.2716 | **8,122** | cluster (63.0%) |
| FIFO | 0.2661 | 8,665 | — |
| LRU | 0.2661 | 18,556 | — |

#### Tabla 4: Comparativa con/sin índice (del CSV `results/aqbr_scan_vs_index.csv`)

| Filas | Scan (μs) | IndexProbe (μs) | Aceleración |
|---|---|---|---|
| 100 | 98 | 15 | 6.5× |
| 1,000 | 1,065 | 34 | 31.3× |
| 5,000 | 5,126 | 42 | 122.0× |
| 10,000 | 15,728 | 49 | 321.0× |
| 50,000 | 75,883 | 62 | 1,223.9× |

### 10.6 Análisis

- **seq_loop**: AQBR 0.0410 vs 0.0008 del resto (51× mejor con buffer=100; 451× con buffer=500). Confirma **H1**.
- **cluster**: CLOCK (0.6300) supera a AQBR (0.6180). En hot set puro, CLOCK captura mejor la localidad sin overhead.
- **Tiempo**: CLOCK es 2.4× más rápido que AQBR en promedio. Confirma **H2**.
- **LRU vs FIFO**: hit rates idénticos (0.2661). Confirma **H3**: workloads sin suficiente localidad temporal no diferencian entre ambas.
- **Índice B+ Tree**: la aceleración crece con el tamaño de la tabla, alcanzando 1,223× para 50,000 filas.

---

## 11. DISCUSIÓN

### Trade-off hit rate vs velocidad
AQBR ofrece el mejor hit rate en loops secuenciales pero paga 2.4× en tiempo. CLOCK es la opción más equilibrada. La elección depende del workload esperado.

### Fortalezas de AQBR
- Detecta explícitamente patrones de looping mediante el término S(f)
- La función de frecuencia auto-normalizante F(f) evita saturación (a diferencia de LFU puro)
- Muestreo parcial (k ≤ 50) limita el overhead de O(n) completo

### Limitaciones
1. Overhead 2.4× frente a CLOCK
2. Peor rendimiento en cluster (hot set puro)
3. Pesos (α, β, γ) fijos — no se ajustan al workload

### Comparación con literatura
LRU (O'Neil) superado por CLOCK en tiempo y por AQBR en hit rate de loops. ARC (Megiddo) ofrece mejoras similares pero con implementación más compleja. AQBR logra resultados competitivos con una fórmula simple de 3 términos.

---

## 12. CONCLUSIONES

### Contribuciones
1. Pipeline SQL completo (CREATE, INSERT, SELECT, UPDATE, DELETE, CREATE INDEX, DROP) con modelo Volcano.
2. Buffer Pool Manager con 4 políticas intercambiables (LRU, FIFO, CLOCK, AQBR).
3. **AQBR**: política adaptativa con prioridad basada en recencia, frecuencia y secuencialidad. Demostró 451× mejor hit rate en seq_loop vs LRU/FIFO/CLOCK (buffer=500).
4. Índices B+ Tree con aceleraciones de hasta 1,223× en búsquedas.
5. 70 pruebas unitarias/de integración pasan correctamente.
6. Resultados completos en CSVs en `results/` para uso directo en informes.

### Trabajo futuro
1. **Transacciones ACID**: WAL + ARIES para atomicidad y durabilidad.
2. **MVCC**: lecturas consistentes sin bloqueos.
3. **Auto-tuning de pesos AQBR**: aprendizaje en línea del hit rate para ajustar α, β, γ dinámicamente.
4. **Hash Index** como alternativa a B+ Tree para búsquedas puntuales.
5. **JOINs multi-tabla** con múltiples condiciones.
6. **Tipos extendidos**: VARCHAR, FLOAT, DATE.

---

## 13. REFERENCIAS

1. Belady, L. A. (1966). A study of replacement algorithms for a virtual-storage computer. *IBM Systems Journal*, 5(2), 78–101.
2. Corbato, F. J. (1968). A paging experiment with the multics system. *MIT Project MAC Report*.
3. Garcia-Molina, H., Ullman, J. D., & Widom, J. (2008). *Database Systems: The Complete Book* (2nd ed.). Pearson.
4. Graefe, G. (1993). Query evaluation techniques for large databases. *ACM Computing Surveys*, 25(2), 73–169.
5. Jiang, S., & Zhang, X. (2002). LIRS: An efficient low inter-reference recency set replacement policy. *ACM SIGMETRICS*, 30(1), 31–42.
6. Megiddo, N., & Modha, D. S. (2003). ARC: A self-tuning, low overhead replacement cache. *Proceedings of the 2nd USENIX Conference on File and Storage Technologies*, 115–130.
7. O'Neil, E. J., O'Neil, P. E., & Weikum, G. (1993). The LRU-K page replacement algorithm for database disk buffering. *ACM SIGMOD*, 22(2), 297–306.
8. Ramakrishnan, R., & Gehrke, J. (2002). *Database Management Systems* (3rd ed.). McGraw-Hill.
9. Sciore, E. (2007). SimpleDB: A simple Java-based multiuser system for teaching database internals. *Proceedings of the 38th SIGCSE Technical Symposium*, 561–565.
10. Silberschatz, A., Korth, H. F., & Sudarshan, S. (2020). *Database System Concepts* (7th ed.). McGraw-Hill.

---

## CHECKLIST DE RÚBRICA

### Estructura Académica Formal (25%)
- [ ] Título claro y descriptivo
- [ ] Resumen de 200–300 palabras
- [ ] Palabras clave (4–8)
- [ ] Introducción con contexto, problema, propuesta y organización
- [ ] Trabajos relacionados (3 sistemas + 5 políticas discutidas)
- [ ] Método propuesto (AQBR) con fórmula, algoritmo y ejemplo
- [ ] Arquitectura con diagrama de capas
- [ ] Diseño detallado (subsecciones 8.1–8.4)
- [ ] Implementación con fragmentos de código
- [ ] Experimentos con 4 tablas cuantitativas y 3 hipótesis
- [ ] Discusión con trade-offs, fortalezas y limitaciones
- [ ] Conclusiones con 6 líneas de trabajo futuro
- [ ] 10 referencias en APA

### Aporte Novedoso (25%)
- [ ] AQBR presentado como contribución principal (Sección 6 completa)
- [ ] Fórmula P(f) = α·R + β·F + γ·S explicada término por término
- [ ] Justificación: LRU/FIFO/CLOCK fallan en loops secuenciales
- [ ] Comparación explícita con ARC y LIRS

### Experimentos y Resultados (25%)
- [ ] Resultados en CSVs listos en `results/` (no requieren re-ejecución)
- [ ] Configuración experimental detallada
- [ ] 7 workloads descritos con sus patrones
- [ ] Tabla 1: Hit rate por (algo, workload) para buffer=100
- [ ] Tabla 2: Tiempo por (algo, workload) para buffer=100
- [ ] Tabla 3: Resumen global (promedio sobre todos los buffers)
- [ ] Tabla 4: Comparativa con/sin índice (5 tamaños de tabla)
- [ ] 3 hipótesis explícitas (H1, H2, H3) verificadas
- [ ] Análisis cuantitativo de cada resultado

### Conclusiones (25%)
- [ ] Responden a los objetivos de la introducción
- [ ] Sintetizan hallazgos con números concretos (451×, 1,223×)
- [ ] Mencionan limitaciones (overhead 2.4×, peor en cluster, pesos fijos)
- [ ] 6 líneas de trabajo futuro viables (ACID, MVCC, auto-tuning, etc.)
- [ ] Conectan con la literatura (LRU, ARC, LIRS)
