# AqbrDB — Educational Database System with Adaptive Buffer Replacement

AqbrDB is a minimal relational database engine written from scratch in C++17, designed for teaching database internals. It implements a full SQL pipeline, B+ Tree indexing, a configurable buffer pool with four replacement policies (LRU, FIFO, CLOCK, **AQBR**), and a Volcano-style query executor.

> **AQBR** (Adaptive Query-Based Replacement) is the novel buffer replacement policy that combines recency, frequency, and sequentiality into a weighted priority score.

---

## Quick Start

```bash
cmake -S . -B build
cmake --build build
./build/aqbrdb_cli repl          # Interactive SQL shell
./build/aqbrdb_cli sql "SELECT * FROM t;"   # Single query
```

### Docker (if available)

```bash
docker build -t aqbrdb .
docker run -it aqbrdb
```

---

## SQL Syntax

| Statement | Example |
|---|---|
| CREATE TABLE | `CREATE TABLE t (id INT, nombre INT, edad INT);` |
| INSERT | `INSERT INTO t VALUES (1, 100, 20);` |
| SELECT | `SELECT * FROM t;` |
| SELECT WHERE | `SELECT * FROM t WHERE edad >= 21;` |
| SELECT ORDER BY | `SELECT * FROM t ORDER BY edad DESC;` |
| SELECT JOIN | `SELECT * FROM t1 JOIN t2 ON t1.id = t2.id;` |
| UPDATE | `UPDATE t SET edad = 23 WHERE id = 3;` |
| DELETE | `DELETE FROM t WHERE id = 5;` |
| CREATE INDEX | `CREATE INDEX ON t (edad);` |
| DROP TABLE | `DROP TABLE t;` |

---

## Architecture

```
CLI / REPL
  → SQL Pipeline (Lexer → Parser → PlanBuilder)
    → Volcano Operators (TableWalker, FilterStep, ColumnPicker, JoinMatcher, IndexProbe)
      → Catalog + B+ Tree Index + Storage Engine (DiskManager, DataPage)
        → Buffer Pool Manager (PagePool + PageTable)
          → ReplacementPolicy: LRU | FIFO | CLOCK | AQBR
```

### Components

| Component | Description |
|---|---|
| **DiskManager** | Raw file I/O, 4096-byte pages, read/write at page granularity |
| **DataPage** | In-memory page with PageMeta header, slot directory, compactable records |
| **StorageEngine** | High-level page alloc/read/write abstraction |
| **PagePool** | Buffer pool: `BufferSlot[]` frames + page table map, pin/unpin, eviction |
| **ReplacementPolicy** | Polymorphic interface: `pageAccess`, `chooseVictim`, `frameAdded`, `frameRemoved` |
| **LRU / FIFO / CLOCK / AQBR** | Four eviction policies implementing the interface |
| **B+ Tree Index** | Leaf nodes (31 entries), internal nodes (63 keys), split on overflow, range scan via next pointers |
| **Volcano Operators** | `open() → next()* → close()` pipeline; TableWalker, FilterStep, ColumnPicker, JoinMatcher, IndexProbe |
| **SQL Pipeline** | Lexer (28 keywords) → Recursive-descent parser (CREATE, INSERT, SELECT, UPDATE, DELETE, DROP) → PlanBuilder |

---

## AQBR Algorithm

### Priority Formula

```
P(f) = α · recency(f) + β · frequency(f) + γ · sequential(f)
```

| Component | Formula | Range | Role |
|---|---|---|---|
| Recency | `1 / (now − lastAccess + 1)` | (0, 1] | Temporal locality |
| Frequency | `count / (count + 1)` | [0, 1) | Self-normalizing popularity |
| Sequential | `neighbors_in_window / 2` | [0, 1] | Spatial scan detection |

Weights: α=0.3, β=0.3, γ=0.4 (fixed once, no per-workload tuning).

### Victim Selection

Samples up to 50 unpinned frames, returns the one with minimum priority. Early exit if `priority < 0.05`. Complexity: O(k) with k ≤ 50 — independent of buffer size.

### Key Innovation

AQBR explicitly models sequential access as a spatial signal: it checks whether adjacent frame IDs (f−1, f+1) appear in a sliding window of the last 20 accesses. This detects scan patterns that LRU, CLOCK, and FIFO completely miss — particularly **sequential looping** (repeated full table scans), common in educational database workloads.

---

## Benchmark Results

All results are in `results/` as ready-to-use CSV files (no re-execution needed):

| File | Description |
|---|---|
| `results/aqbr_raw.csv` | 1,120 individual runs (4 algos × 4 buffers × 7 workloads × 10 reps) |
| `results/aqbr_summary.csv` | Averages per (algo, workload, buffer) with std dev |
| `results/aqbr_overall.csv` | Global average per algorithm |
| `results/aqbr_hit_rate_buf100.csv` | Hit rate matrix for buffer=100 |
| `results/aqbr_time_buf100.csv` | Time (μs) matrix for buffer=100 |
| `results/aqbr_scan_vs_index.csv` | Full table scan vs IndexProbe comparison |

### Global Average

| Algorithm | Hit Rate | Avg Time (μs) | Best At |
|---|---|---|---|
| **AQBR** | **0.3106** | 19,480 | seq_loop (36.1%), scan_mix (41.7%) |
| CLOCK | 0.2716 | **8,122** | cluster (63.0%) |
| FIFO | 0.2661 | 8,665 | — |
| LRU | 0.2661 | 18,556 | — |

### Scan vs IndexProbe

| Rows | Scan (μs) | IndexProbe (μs) | Speedup |
|---|---|---|---|
| 100 | 98 | 15 | 6.5× |
| 1,000 | 1,065 | 34 | 31.3× |
| 10,000 | 15,728 | 49 | 321.0× |
| 50,000 | 75,883 | 62 | 1,223.9× |

### Key Findings

- **AQBR dominates in looped sequential** (seq_loop): 36.1% hit rate vs 0.08% for LRU/FIFO/CLOCK (451× at buffer=500).
- **CLOCK is fastest** (8,122 μs avg) with competitive hit rate — best balance for general workloads.
- **AQBR pays 2.4× time overhead** for its sampling and priority calculation, achieving up to 451× better hit rate in sequential loops.
- **B+ Tree index accelerates point lookups** by up to 1,223× vs full table scan.

---

## Tests

```bash
ctest --test-dir build   # 70 tests
```

Tests cover: buffer manager (LRU, pin/unpin, eviction), storage engine, B+ Tree (insert, search, range scan), SQL pipeline (CREATE, INSERT, SELECT, JOIN, INDEX), and query operators.

---

## Repository Structure

```
include/aqbrdb/
├── cache/        replacement_policy.hpp, lru/fifo/clock/aqbr_evictor.hpp, page_pool.hpp
├── core/         types.hpp (PageId, FrameId, kPageSize)
├── exec/         table_walker.hpp, filter_step.hpp, column_picker.hpp, join_matcher.hpp, index_probe.hpp
├── io/           data_page.hpp, disk_access.hpp, storage_engine.hpp
├── sql/          lexer.hpp, parser.hpp, plan_builder.hpp
├── tree/         btree_index.hpp
├── catalog/      catalog.hpp
└── repl/         cli_repl.hpp
src/
├── cache/        lru/fifo/clock/aqbr_evictor.cpp, page_pool.cpp
├── io/           data_page.cpp, disk_access.cpp, storage_engine.cpp
├── sql/          lexer.cpp, parser.cpp, plan_builder.cpp
├── exec/         table_walker.cpp, filter_step.cpp, column_picker.cpp, join_matcher.cpp, index_probe.cpp
├── tree/         btree_index.cpp
├── catalog/      catalog.cpp
├── repl/         cli_repl.cpp
├── bench/        bench_aqbr.cpp, bench_buffer_hit_rate.cpp, bench_scan_vs_index.cpp
└── main.cpp
scripts/
├── aggregate_results.py    Generate summary CSVs from raw benchmark data
└── plot_results.py         Generate PNG plots from CSV
results/                    Benchmark CSVs (ready to use)
plots/                      Generated figures (4 PNGs)
Guia_Informe.md             Detailed guide for the technical report (Spanish)
Guia_Articulo.md             Academic paper guide with AQBR method section (Spanish)
```

---

## References

1. Ramakrishnan, R. & Gehrke, J. *Database Management Systems*, 3rd ed. McGraw-Hill, 2003.
2. Graefe, G. *Volcano — An Extensible and Parallel Query Evaluation System*. IEEE TKDE, 1994.
3. Comer, D. *The Ubiquitous B-Tree*. ACM Computing Surveys, 11(2), 1979.
4. O'Neil, E. J. et al. *The LRU-K Page Replacement Algorithm for Database Disk Buffering*. ACM SIGMOD, 1993.
5. Corbato, F. J. *A Paging Experiment with the Multics System*. MIT, 1968.
6. Megiddo, N. & Modha, D. S. *ARC: A Self-Tuning, Low Overhead Replacement Cache*. USENIX FAST, 2003.
7. Jiang, S. & Zhang, X. *LIRS: An Efficient Low Inter-reference Recency Set Replacement Policy*. ACM SIGMETRICS, 2002.
