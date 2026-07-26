# Plan: AqbrDB + AQBR Paper

## Objetivo

Transformar el proyecto **DinoDB** (Mini SGBD en C++ con Storage Manager, Buffer Manager LRU, B+ Tree, Volcano Query Processor) en **AqbrDB**, agregando el algoritmo **AQBR (Adaptive Query-Based Replacement)** como aporte novedoso, con benchmarks contra FIFO/LRU/CLOCK, y generar datos para un paper publicable.

---

## Fase 0: Rebranding a AqbrDB

### 0.1 README.md

- Eliminar sección de Integrantes (líneas 299-306)
- Eliminar sección de Información Académica (líneas 311-315)
- Eliminar referencias a UNSA, curso, profesor, año
- Cambiar título a `# AqbrDB - Mini SGBD en C++`
- Cambiar paths de ejemplo de `/home/lorenzo/UNSA/2026A/BDII/DinoDB` a rutas genéricas
- Actualizar badges y referencias al nombre `DinoDB` → `AqbrDB`

### 0.2 CMakeLists.txt (raíz)

| Actual | Nuevo |
|--------|-------|
| `project(MiniSGBD ...)` | `project(AqbrDB ...)` |
| `dinodb_cli` | `aqbrdb_cli` |
| `dinodb_demo` | `aqbrdb_demo` |
| `bench_scan_vs_index` | `aqbrdb_bench_scan_vs_index` |
| `bench_buffer_hit_rate` | `aqbrdb_bench_buffer` |
| `dinodb_cli.cpp` | `aqbrdb_cli.cpp` |
| `dinodb_demo.cpp` | `aqbrdb_demo.cpp` |

### 0.3 Renombrar archivos

| Actual | Nuevo |
|--------|-------|
| `src/cli/dinodb_cli.cpp` | `src/cli/aqbrdb_cli.cpp` |
| `src/demo/dinodb_demo.cpp` | `src/demo/aqbrdb_demo.cpp` |

### 0.4 Modificar C++ sources (strings)

**`src/cli/aqbrdb_cli.cpp`:**
- `"DinoDB CLI - Semana 13"` → `"AqbrDB CLI"`
- `"dinodb_cli"` (en help text) → `"aqbrdb_cli"`
- `"dinodb_cli_table.db"` → `"aqbrdb_cli_table.db"`
- `"dinodb_cli_index.db"` → `"aqbrdb_cli_index.db"`
- `"Inicializado DinoDB CLI"` → `"Inicializado AqbrDB CLI"`

**`src/demo/aqbrdb_demo.cpp`:**
- `"DinoDB demo final"` → `"AqbrDB demo final"`
- `"dinodb_demo_table.db"` → `"aqbrdb_demo_table.db"`
- `"dinodb_demo_index.db"` → `"aqbrdb_demo_index.db"`

**`src/query/external_merge_sort.cpp`:**
- `"dinodb_sort_run_"` → `"aqbrdb_sort_run_"`

### 0.5 Modificar tests (8 archivos)

**`tests/test_storage_full.cpp`:**
- `dinodb_file_new.db` → `aqbrdb_file_new.db`
- `dinodb_file_roundtrip.db` → `aqbrdb_file_roundtrip.db`
- `dinodb_file_offset.db` → `aqbrdb_file_offset.db`
- `dinodb_file_size.db` → `aqbrdb_file_size.db`
- `dinodb_disk_alloc.db` → `aqbrdb_disk_alloc.db`
- `dinodb_disk_write.db` → `aqbrdb_disk_write.db`
- `dinodb_disk_many.db` → `aqbrdb_disk_many.db`
- `dinodb_disk_ids.db` → `aqbrdb_disk_ids.db`
- `dinodb_disk_missing.db` → `aqbrdb_disk_missing.db`
- `dinodb_disk_restart.db` → `aqbrdb_disk_restart.db`

**`tests/test_buffer_manager.cpp`:**
- `dinodb_buffer_new.db` → `aqbrdb_buffer_new.db`
- `dinodb_buffer_fetch.db` → `aqbrdb_buffer_fetch.db`
- `dinodb_buffer_persist.db` → `aqbrdb_buffer_persist.db`
- `dinodb_buffer_free.db` → `aqbrdb_buffer_free.db`
- `dinodb_buffer_many.db` → `aqbrdb_buffer_many.db`
- `dinodb_buffer_lru.db` → `aqbrdb_buffer_lru.db`
- `dinodb_buffer_full.db` → `aqbrdb_buffer_full.db`
- `dinodb_buffer_flush_page.db` → `aqbrdb_buffer_flush_page.db`
- `dinodb_buffer_flush_all.db` → `aqbrdb_buffer_flush_all.db`
- `dinodb_buffer_delete.db` → `aqbrdb_buffer_delete.db`
- `dinodb_buffer_unpin_missing.db` → `aqbrdb_buffer_unpin_missing.db`

**`tests/test_buffer_metrics.cpp`:**
- `dinodb_week09_buffer_metrics.db` → `aqbrdb_buffer_metrics.db`
- `dinodb_week09_buffer_metrics_reset.db` → `aqbrdb_buffer_metrics_reset.db`

**`tests/test_bplus_tree.cpp`:**
- `dinodb_week07_btree_search.db` → `aqbrdb_btree_search.db`
- `dinodb_week07_btree_update.db` → `aqbrdb_btree_update.db`
- `dinodb_week08_btree_range.db` → `aqbrdb_btree_range.db`
- `dinodb_week10_btree_empty_range.db` → `aqbrdb_btree_empty_range.db`
- `dinodb_final_btree_persistent.db` → `aqbrdb_btree_persistent.db`

**`tests/test_query_basic.cpp`:**
- `dinodb_seqscan_persistent.db` → `aqbrdb_seqscan_persistent.db`

**`tests/test_query_sort.cpp`:**
- `dinodb_sort_runs_test` → `aqbrdb_sort_runs_test`
- `dinodb_sort_run_` → `aqbrdb_sort_run_`

**`tests/test_query_index.cpp`:**
- `dinodb_query_index_point.db` → `aqbrdb_query_index_point.db`
- `dinodb_query_index_range.db` → `aqbrdb_query_index_range.db`
- `dinodb_query_index_persistent_table_point.db` → `aqbrdb_index_persistent_table_point.db`
- `dinodb_query_index_persistent_index_point.db` → `aqbrdb_index_persistent_index_point.db`
- `dinodb_query_index_persistent_table_range.db` → `aqbrdb_index_persistent_table_range.db`
- `dinodb_query_index_persistent_index_range.db` → `aqbrdb_index_persistent_index_range.db`

**`tests/test_query_join.cpp`:** Sin cambios (no usa nombres de archivo)

### 0.6 .gitignore

- Actualizar referencias si es necesario

---

## Fase 1: Interfaz de Replacement Policy (Pluggable)

### 1.1 Crear `include/buffer/replacement_policy.hpp`

```cpp
#ifndef REPLACEMENT_POLICY_HPP
#define REPLACEMENT_POLICY_HPP

#include "common/types.hpp"
#include <string>

class ReplacementPolicy {
public:
    virtual ~ReplacementPolicy() = default;

    virtual void page_access(frame_id_t frame_id) = 0;
    virtual frame_id_t choose_victim() = 0;
    virtual void frame_added(frame_id_t frame_id) = 0;
    virtual void frame_removed(frame_id_t frame_id) = 0;
    virtual std::string name() const = 0;
};

#endif
```

### 1.2 Modificar `include/buffer/lru_replacer.hpp`

- Hacer que `LRUReplacer` herede de `ReplacementPolicy`
- Agregar `name()` → `"LRU"`

### 1.3 Modificar `src/buffer/lru_replacer.cpp`

- Ajustar firmas si es necesario para implementar la interfaz

### 1.4 Modificar `include/buffer/buffer_manager.hpp`

- Cambiar `LRUReplacer replacer_` por `std::unique_ptr<ReplacementPolicy> policy_`
- Constructor: `BufferManager(size_t pool_size, DiskManager& disk, std::unique_ptr<ReplacementPolicy> policy)`
- Métodos internos que usaban `replacer_` ahora usan `policy_->`

### 1.5 Modificar `src/buffer/buffer_manager.cpp`

- Actualizar todas las referencias a `replacer_` → `policy_`
- Actualizar constructor

### 1.6 Actualizar todos los callers de BufferManager

Buscar todas las instancias donde se construye `BufferManager` y agregar el parámetro de política. Esto incluye:

- `src/index/bplus_tree.cpp`
- `src/demo/aqbrdb_demo.cpp`
- `src/cli/aqbrdb_cli.cpp`
- `src/bench/bench_scan_vs_index.cpp`
- `src/bench/bench_buffer_hit_rate.cpp`
- `tests/test_buffer_manager.cpp`
- `tests/test_buffer_metrics.cpp`
- `tests/test_bplus_tree.cpp`
- `tests/test_query_index.cpp`

Cada constructor existente como:
```cpp
BufferManager bm(pool_size, disk);
```
Cambia a:
```cpp
BufferManager bm(pool_size, disk, std::make_unique<LRUReplacer>());
```

### 1.7 Modificar `src/buffer/CMakeLists.txt`

- Agregar nuevos archivos fuente a la librería `buffer`

---

## Fase 2: Implementar AQBRReplacer

### 2.1 Crear `include/buffer/aqbr_replacer.hpp`

```cpp
#ifndef AQBR_REPLACER_HPP
#define AQBR_REPLACER_HPP

#include "buffer/replacement_policy.hpp"
#include "common/types.hpp"
#include <deque>
#include <unordered_map>
#include <string>

class AQBRReplacer : public ReplacementPolicy {
public:
    explicit AQBRReplacer(size_t capacity,
                          double alpha = 0.5,
                          double beta = 0.3,
                          double gamma = 0.2);

    void page_access(frame_id_t frame_id) override;
    frame_id_t choose_victim() override;
    void frame_added(frame_id_t frame_id) override;
    void frame_removed(frame_id_t frame_id) override;
    std::string name() const override;

    // Para benchmarks
    void set_weights(double alpha, double beta, double gamma);
    void clear_stats();

private:
    struct PageStats {
        int access_count = 0;
        int last_access_time = 0;
        double cached_priority = 0.0;
        bool dirty_priority = true;
    };

    double recency_score(int last_access, int current_time) const;
    double frequency_score(int count, int max_count) const;
    double sequential_score(frame_id_t frame_id) const;
    double calculate_priority(frame_id_t frame_id);
    void update_sequential_window(frame_id_t frame_id);

    size_t capacity_;
    double alpha_, beta_, gamma_;
    int clock_ = 0;

    std::unordered_map<frame_id_t, PageStats> stats_;
    std::unordered_map<frame_id_t, bool> pins_;      // frame_id → is_pinned
    std::deque<frame_id_t> sequential_window_;        // sliding window
    static constexpr size_t WINDOW_SIZE = 20;
};

#endif
```

### 2.2 Crear `src/buffer/aqbr_replacer.cpp`

```cpp
#include "buffer/aqbr_replacer.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

AQBRReplacer::AQBRReplacer(size_t capacity, double alpha, double beta, double gamma)
    : capacity_(capacity), alpha_(alpha), beta_(beta), gamma_(gamma) {}

void AQBRReplacer::page_access(frame_id_t frame_id) {
    auto& stat = stats_[frame_id];
    stat.access_count++;
    stat.last_access_time = clock_++;
    stat.dirty_priority = true;
    pins_[frame_id] = true;
    update_sequential_window(frame_id);
}

frame_id_t AQBRReplacer::choose_victim() {
    frame_id_t victim = INVALID_FRAME_ID;
    double min_priority = std::numeric_limits<double>::max();

    for (auto& [fid, pinned] : pins_) {
        if (pinned) continue;
        double prio = calculate_priority(fid);
        if (prio < min_priority) {
            min_priority = prio;
            victim = fid;
        }
    }

    return victim;
}

void AQBRReplacer::frame_added(frame_id_t frame_id) {
    pins_[frame_id] = false;
    stats_[frame_id] = PageStats{};
}

void AQBRReplacer::frame_removed(frame_id_t frame_id) {
    pins_.erase(frame_id);
    stats_.erase(frame_id);
}

std::string AQBRReplacer::name() const { return "AQBR"; }

void AQBRReplacer::set_weights(double alpha, double beta, double gamma) {
    alpha_ = alpha; beta_ = beta; gamma_ = gamma;
}

void AQBRReplacer::clear_stats() {
    stats_.clear();
    clock_ = 0;
}

double AQBRReplacer::recency_score(int last_access, int current_time) const {
    return 1.0 / (current_time - last_access + 1);
}

double AQBRReplacer::frequency_score(int count, int max_count) const {
    if (max_count == 0) return 0.0;
    return static_cast<double>(count) / max_count;
}

double AQBRReplacer::sequential_score(frame_id_t frame_id) const {
    if (sequential_window_.size() < 2) return 0.0;

    int sequential_transitions = 0;
    int total_transitions = static_cast<int>(sequential_window_.size()) - 1;

    for (size_t i = 1; i < sequential_window_.size(); ++i) {
        if (sequential_window_[i] == sequential_window_[i - 1] + 1) {
            sequential_transitions++;
        }
    }

    return static_cast<double>(sequential_transitions) / total_transitions;
}

double AQBRReplacer::calculate_priority(frame_id_t frame_id) {
    auto it = stats_.find(frame_id);
    if (it == stats_.end()) return 0.0;

    auto& stat = it->second;
    if (!stat.dirty_priority && stat.cached_priority != 0.0) {
        return stat.cached_priority;
    }

    int max_count = 1;
    for (const auto& [_, s] : stats_) {
        max_count = std::max(max_count, s.access_count);
    }

    double rec = recency_score(stat.last_access_time, clock_);
    double freq = frequency_score(stat.access_count, max_count);
    double seq = sequential_score(frame_id);

    stat.cached_priority = alpha_ * rec + beta_ * freq + gamma_ * seq;
    stat.dirty_priority = false;
    return stat.cached_priority;
}

void AQBRReplacer::update_sequential_window(frame_id_t frame_id) {
    sequential_window_.push_back(frame_id);
    if (sequential_window_.size() > WINDOW_SIZE) {
        sequential_window_.pop_front();
    }
    // Marcar prioridades como sucias para recalcular
    for (auto& [_, stat] : stats_) {
        stat.dirty_priority = true;
    }
}
```

---

## Fase 3: Implementar Baselines

### 3.1 FIFOReplacer

**Crear** `include/buffer/fifo_replacer.hpp`:
```cpp
class FIFOReplacer : public ReplacementPolicy {
    std::queue<frame_id_t> queue_;
    std::unordered_set<frame_id_t> in_queue_;
    size_t capacity_;
public:
    explicit FIFOReplacer(size_t capacity);
    void page_access(frame_id_t frame_id) override;
    frame_id_t choose_victim() override;
    void frame_added(frame_id_t frame_id) override;
    void frame_removed(frame_id_t frame_id) override;
    std::string name() const override;
};
```

**Crear** `src/buffer/fifo_replacer.cpp`.

### 3.2 CLOCKReplacer

**Crear** `include/buffer/clock_replacer.hpp`:
```cpp
class CLOCKReplacer : public ReplacementPolicy {
    std::vector<frame_id_t> clock_hand_;
    std::unordered_map<frame_id_t, bool> ref_bits_;
    std::unordered_set<frame_id_t> in_clock_;
    size_t capacity_;
    size_t hand_ = 0;
public:
    explicit CLOCKReplacer(size_t capacity);
    void page_access(frame_id_t frame_id) override;
    frame_id_t choose_victim() override;
    void frame_added(frame_id_t frame_id) override;
    void frame_removed(frame_id_t frame_id) override;
    std::string name() const override;
};
```

**Crear** `src/buffer/clock_replacer.cpp`.

---

## Fase 4: Benchmark AQBR

### 4.1 Crear `src/bench/bench_aqbr.cpp`

Workloads sintéticos:

| Workload | Descripción | Accesos |
|----------|-------------|---------|
| `seq` | 1, 2, 3, ..., N (full scan) | N=1000 |
| `rep` | misma página repetida N veces | N=1000 |
| `mix` | bloques secuenciales intercalados con aleatorios | N=1000 |
| `rand` | páginas aleatorias uniformes en [0, 999] | N=1000 |

Buffer sizes: 50, 100, 200, 500

Algoritmos: FIFO, LRU, CLOCK, AQBR

10 repeticiones por cada configuración (algoritmo × workload × buffer_size)

Métricas por ejecución:
- Hit Rate (`hits / total`)
- Misses
- Disk Reads (misses × 1)
- Reemplazos
- Tiempo (us)

Salida CSV:
```csv
algo,workload,buffer_size,hit_rate,misses,reads,replacements,time_us
lru,seq,50,0.65,350,350,300,15000
aqbr,seq,50,0.82,180,180,150,9000
...
```

### 4.2 Modificar `CMakeLists.txt`

Agregar target:
```cmake
add_executable(aqbrdb_bench_aqbr src/bench/bench_aqbr.cpp)
target_link_libraries(aqbrdb_bench_aqbr PRIVATE buffer)
target_include_directories(aqbrdb_bench_aqbr PRIVATE ${PROJECT_SOURCE_DIR}/include)
```

---

## Fase 5: Script de gráficas

### 5.1 Crear `scripts/plot_results.py`

- Lee CSV de stdin o archivo
- Genera 4 gráficas con matplotlib:
  1. **Hit Rate vs Buffer Size** (una línea por algoritmo, facets por workload)
  2. **Disk Reads vs Buffer Size** (ídem)
  3. **Execution Time vs Buffer Size** (ídem)
  4. **Radar chart** comparando AQBR vs LRU vs FIFO vs CLOCK

Formato de salida: PNG en `plots/` directory.

---

## Fase 6: Paper

### 6.1 Crear `paper/paper.md`

Estructura basada en `AQDB.md`:

1. **Introducción**
   - Buffer Management en SGBD
   - Limitaciones de políticas clásicas (FIFO, LRU, CLOCK)
   - Propuesta: AQBR

2. **Arquitectura de AqbrDB**
   - Storage Manager
   - Buffer Manager con política pluggable
   - B+ Tree Index
   - Volcano Query Processor

3. **AQBR: Adaptive Query-Based Replacement**
   - 3.1 Recency Score
   - 3.2 Frequency Score
   - 3.3 Sequential Pattern Detection
   - 3.4 Priority Function
   - 3.5 Selección de Víctima
   - Pseudocódigo

4. **Evaluación Experimental**
   - 4.1 Configuración (workloads, buffer sizes, hardware)
   - 4.2 Hit Rate
   - 4.3 Disk I/O
   - 4.4 Tiempo de Ejecución
   - 4.5 Análisis de Pesos (α, β, γ)
   - Tablas y gráficas

5. **Trabajo Relacionado**
   - LRU-K (O'Neil et al., 1993)
   - 2Q (Johnson & Shasha, 1994)
   - ARC (Megiddo & Modha, 2003)
   - LIRS (Jiang & Zhang, 2005)

6. **Conclusiones y Trabajo Futuro**
   - Resultados
   - Limitaciones
   - Autoajuste de pesos, ML, integración con optimizador

### 6.2 Formato

- Markdown → convertido a PDF con Pandoc + Eisvogel template
- Figuras: `paper/figures/`

---

## Resumen de archivos

### Archivos NUEVOS (13)

| Archivo | Contenido |
|---------|-----------|
| `include/buffer/replacement_policy.hpp` | Interfaz abstracta para políticas de reemplazo |
| `include/buffer/aqbr_replacer.hpp` | Header de AQBR |
| `include/buffer/fifo_replacer.hpp` | Header de FIFO |
| `include/buffer/clock_replacer.hpp` | Header de CLOCK |
| `src/buffer/aqbr_replacer.cpp` | Implementación de AQBR (~120 líneas) |
| `src/buffer/fifo_replacer.cpp` | Implementación de FIFO (~30 líneas) |
| `src/buffer/clock_replacer.cpp` | Implementación de CLOCK (~50 líneas) |
| `src/bench/bench_aqbr.cpp` | Benchmark AQBR vs FIFO vs LRU vs CLOCK (~250 líneas) |
| `scripts/plot_results.py` | Generación de gráficas |
| `paper/paper.md` | Paper en markdown |
| `PLAN.md` | Este documento |

### Archivos MODIFICADOS (20+)

| Archivo | Cambio |
|---------|--------|
| `README.md` | Rebranding completo |
| `CMakeLists.txt` | Project name, exec names, nuevos targets |
| `src/buffer/CMakeLists.txt` | Nuevos sources |
| `include/buffer/lru_replacer.hpp` | Implementar interfaz |
| `include/buffer/buffer_manager.hpp` | Usar ReplacementPolicy* |
| `src/buffer/lru_replacer.cpp` | Ajustar firmas |
| `src/buffer/buffer_manager.cpp` | s/replacer_/policy_/ |
| `src/index/bplus_tree.cpp` | Constructor BufferManager con LRU |
| `src/cli/dinodb_cli.cpp` → `aqbrdb_cli.cpp` | Renombrar + strings |
| `src/demo/dinodb_demo.cpp` → `aqbrdb_demo.cpp` | Renombrar + strings |
| `src/query/external_merge_sort.cpp` | string prefix |
| `src/bench/bench_scan_vs_index.cpp` | Constructor BufferManager |
| `src/bench/bench_buffer_hit_rate.cpp` | Constructor BufferManager |
| `tests/test_buffer_manager.cpp` | Strings + constructors |
| `tests/test_buffer_metrics.cpp` | Strings + constructors |
| `tests/test_bplus_tree.cpp` | Strings + constructors |
| `tests/test_query_index.cpp` | Strings + constructors |
| `tests/test_storage_full.cpp` | Strings |
| `tests/test_query_basic.cpp` | Strings |
| `tests/test_query_sort.cpp` | Strings |
| `.gitignore` | Actualizar referencias |

### Archivos RENOMBRADOS (2)

| Actual | Nuevo |
|--------|-------|
| `src/cli/dinodb_cli.cpp` | `src/cli/aqbrdb_cli.cpp` |
| `src/demo/dinodb_demo.cpp` | `src/demo/aqbrdb_demo.cpp` |

---

## Dependencias entre fases

```
Fase 0 (Rebranding)
    │
    ▼
Fase 1 (Interfaz ReplacementPolicy + BufferManager refactor)
    │
    ├──► Fase 2 (AQBRReplacer)
    ├──► Fase 3 (FIFOReplacer, CLOCKReplacer)
    │
    ▼
Fase 4 (Benchmark)
    │
    ▼
Fase 5 (Gráficas)
    │
    ▼
Fase 6 (Paper)
```

Las fases 2 y 3 son independientes entre sí (pueden hacerse en paralelo).

La Fase 0 es independiente de las demás (solo cambios cosméticos).

---

## Estimación de esfuerzo

| Fase | Archivos | Líneas nuevas | Líneas modificadas | Dependencias |
|------|----------|---------------|-------------------|--------------|
| 0 | 20+ | 0 | ~200 | Ninguna |
| 1 | 5 | ~30 | ~80 | Ninguna |
| 2 | 2 | ~200 | 0 | Fase 1 |
| 3 | 4 | ~100 | 0 | Fase 1 |
| 4 | 2 | ~300 | ~10 | Fases 1-3 |
| 5 | 1 | ~150 | 0 | Fase 4 |
| 6 | 1 | ~300 | 0 | Fase 5 |
| **Total** | **~35** | **~1080** | **~290** | |
