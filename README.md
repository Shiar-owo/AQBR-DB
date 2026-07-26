# AqbrDB - Mini SGBD en C++

![C++](https://img.shields.io/badge/C++-17-blue.svg)
![CMake](https://img.shields.io/badge/CMake-3.20+-green.svg)
![Estado](https://img.shields.io/badge/Estado-Avance%20funcional-yellow)
![Licencia](https://img.shields.io/badge/Licencia-Academica-lightgrey)

AqbrDB es un Mini Sistema Gestor de Bases de Datos desarrollado en C++17 con fines academicos. El objetivo del proyecto es construir desde cero los componentes internos basicos de un motor de almacenamiento y consultas: paginas persistentes, Buffer Pool, indice B+ Tree y operadores relacionales bajo el modelo Volcano, incorporando el algoritmo de reemplazo de buffers **AQBR (Adaptive Query-Based Replacement)** como politica novedosa.

---

## Estado Actual

El proyecto ya cuenta con una base funcional y probada para la sustentacion practica. La suite automatizada actual valida IO, Cache, B+ Tree, metricas, operadores de consulta, `IndexProbe` y la demo final.

| Modulo | Estado | Alcance actual |
|--------|--------|----------------|
| IO Layer (Storage Engine) | Implementado y probado | Archivos binarios, paginas fijas de 4 KB, Slot Directory, insercion, lectura, eliminacion, compactacion y persistencia. |
| Cache Layer (Buffer Pool) | Implementado y probado | Buffer Pool configurable, Page Table, LRU, pin/unpin, dirty bit, flush y metricas de hit rate. |
| B+ Tree Index | Implementado y probado | Nodos almacenados como paginas mediante Page Pool, busqueda puntual, rango, split de hojas, split de nodos internos, altura mayor a 2 y metadatos persistentes. |
| Query Processor | Implementado y probado | Modelo Volcano con `TableWalker` en memoria o sobre paginas persistentes, `FilterStep`, `ColumnPicker`, `JoinMatcher`, `DiskSorter` con runs temporales e `IndexProbe` sobre tablas en memoria o persistentes. |
| Demo final | Implementada | Ejecutable `aqbrdb_demo` que carga 10,000 registros, construye indice, compara scan secuencial vs indice y muestra metricas del Buffer Pool. |

---

## Arquitectura

El sistema esta organizado en capas. Cada capa superior depende de los servicios de la capa inferior.

```text
+-------------------------------------+
| Query Processor  (Volcano)          |
| TableWalker, FilterStep,            |
| ColumnPicker, JoinMatcher,          |
| DiskSorter, IndexProbe              |
+-------------------------------------+
| B+ Tree Index                       |
| BTreeIndex: insert, search,         |
| rangeScan, splits, metadata         |
+-------------------------------------+
| Cache Layer                         |
| PagePool, Page Table, LRU,          |
| pin/unpin, dirty bit, hit rate      |
+-------------------------------------+
| IO Layer                            |
| DiskAccess, StorageEngine,          |
| DataPage, Slot Directory, fsync     |
+-------------------------------------+
```

---

## Estructura del Repositorio

```text
AqbrDB/
├── include/
│   └── aqbrdb/
│       ├── core/         # Types, RecordAddr, constantes
│       ├── io/           # DataPage, DiskAccess, StorageEngine
│       ├── cache/        # PagePool, LRUEvictor
│       ├── tree/         # BTreeIndex
│       └── exec/         # QueryStep, operadores Volcano
├── src/
│   ├── io/
│   ├── cache/
│   ├── tree/
│   ├── exec/
│   ├── cli/             # aqbrdb_cli.cpp
│   ├── demo/            # aqbrdb_demo.cpp
│   └── bench/           # Benchmarks
├── tests/               # Pruebas con Google Test
├── docs/                # Avances/documentacion semanal
├── data/                # Se genera en ejecucion; no versionada
├── CMakeLists.txt
└── README.md
```

---

## Compilacion

Requisitos:

- Compilador C++17: GCC 12+ o Clang 15+.
- CMake 3.20 o superior.
- Git.

Se recomienda usar un directorio de build nuevo. Si existe un `build/` antiguo generado desde otra ruta, puede fallar por cache de CMake.

```bash
cmake -S . -B build-local
cmake --build build-local
```

Ejecutar pruebas:

```bash
cd build-local
ctest --output-on-failure
```

Ejecutar benchmarks reproducibles:

```bash
./build-local/aqbrdb_bench_scan_vs_index 10000 7777
./build-local/aqbrdb_bench_buffer 256
```

Ejecutar la demo final:

```bash
./build-local/aqbrdb_demo
```

Salida esperada aproximada:

```text
AqbrDB demo final
Registros cargados: 10000
Altura B+ Tree: 3
Busqueda secuencial key=7777: encontrado en ... us
Busqueda por indice key=7777: encontrado en ... us
Buffer hits: ...
Range IndexProbe [100,109]: 10 tuplas
```

---

## Pruebas Automatizadas

La suite cubre los modulos principales:

- `test_storage_full`: `DiskAccess`, `DataPage`, `StorageEngine`, serializacion y persistencia.
- `test_buffer_manager`: `PagePool`, `LRUEvictor`, pin/unpin, dirty bit, flush y delete.
- `test_bplus_tree`: insercion, busqueda, actualizacion, rangos, split de hojas, split interno, altura mayor a 2 y reapertura del indice desde disco.
- `test_buffer_metrics`: aciertos, fallos, `hitRate` y reinicio de metricas.
- `test_query_basic`: `TableWalker` en memoria, `TableWalker` sobre paginas persistentes, `FilterStep` y `ColumnPicker`.
- `test_query_join`: `JoinMatcher`.
- `test_query_sort`: `DiskSorter` con runs temporales persistidos.
- `test_query_index`: `IndexProbe` puntual y por rango usando `BTreeIndex`.

Ultima verificacion realizada: **45/45 pruebas exitosas** (100%).

---

## AqbrDB CLI

`aqbrdb_cli` es una demo por comandos enfocada en Storage Engine, Buffer Pool, B+ Tree persistente y consultas por indice mediante `IndexProbe`. No intenta ser SQL.

Comandos principales:

```bash
./build-local/aqbrdb_cli init
./build-local/aqbrdb_cli insert 10 100
./build-local/aqbrdb_cli insert-bulk 10000
./build-local/aqbrdb_cli find 7777
./build-local/aqbrdb_cli range 100 109
./build-local/aqbrdb_cli stats
./build-local/aqbrdb_cli reopen-check 7777
```

La CLI usa por defecto:

```text
data/aqbrdb_cli_table.db
data/aqbrdb_cli_index.db
```

Tambien se puede indicar otro directorio al final de cada comando:

```bash
./build-local/aqbrdb_cli init data/data_dir
./build-local/aqbrdb_cli insert-bulk 10000 data/data_dir
./build-local/aqbrdb_cli find 7777 data/data_dir
```

Esta demo permite mostrar que los registros se guardan en paginas/slots reales, que el indice B+ persiste en disco, que se puede reabrir el arbol y que las busquedas/rangos pasan por el Buffer Pool.

---

## Demo Practica

`aqbrdb_demo` esta pensado para la sustentacion, no como una consola interactiva. La demo realiza automaticamente los pasos minimos solicitados por la consigna:

1. Crea un archivo de indice en `data/aqbrdb_demo_index.db`.
2. Carga 10,000 registros de prueba.
3. Construye un B+ Tree persistido mediante Buffer Pool.
4. Ejecuta una busqueda secuencial sobre la tabla.
5. Ejecuta una busqueda por indice usando `IndexProbe`.
6. Ejecuta un rango `[100,109]`.
7. Muestra altura del arbol, tiempos aproximados y metricas del Buffer Pool.

La demo principal usa una tabla persistente (`DiskBackedTable`) y un indice B+ separado. La busqueda secuencial pasa por `TableWalker`; la busqueda puntual y el rango pasan por `IndexProbe`.

---

## Roadmap de Prioridad Intermedia

Estas mejoras aumentarian la fidelidad del proyecto como Mini SGBD, pero no son estrictamente necesarias para demostrar los modulos obligatorios ya implementados.

| Mejora | Estado | Objetivo |
|--------|--------|----------|
| `TableWalker` sobre paginas reales | Implementado | `DiskBackedTable` serializa tuplas en slots reales y `TableWalker` puede recorrerlas desde disco. |
| Tabla persistente | Implementado basico | `DiskBackedTable` inserta tuplas en paginas, lee por `RecordAddr` y permite recorrido secuencial; falta catalogo/esquema general. |
| `DiskSorter` con runs temporales | Implementado | Escribe runs binarios temporales y los consume durante el merge. |
| Benchmarks reproducibles | Implementado | `aqbrdb_bench_scan_vs_index` y `aqbrdb_bench_buffer` generan salida CSV. |
| CLI basico | Implementado | Expone `init`, `insert`, `insert-bulk`, `find`, `range`, `stats` y `reopen-check` desde terminal. |
| Build local recomendado | Documentado | `build-local/` esta ignorado por Git; regenerar con `cmake -S . -B build-local`. |

---

## Roadmap de Prioridad Baja / Documentacion

Estas tareas mejoran la presentacion final, mantenibilidad y claridad del repositorio.

| Mejora | Estado | Objetivo |
|--------|--------|----------|
| Informe final en PDF | Pendiente | Consolidar arquitectura, snippets clave, resultados y conclusiones. |
| Diagramas renderizados | Pendiente | Incluir diagramas de arquitectura, flujo del Buffer Pool y estructura del B+ Tree. |
| Capturas de consola | Pendiente | Agregar evidencia visual de compilacion, pruebas y ejecucion de `aqbrdb_demo`. |
| Tabla de resultados | Pendiente | Documentar tiempos de scan vs indice y metricas de hit rate bajo varias cargas. |
| Presentacion de sustentacion | Pendiente | Preparar diapositivas con decisiones de diseno y demostracion practica. |
| Comentarios tecnicos finales | Parcial | Revisar que las funciones criticas tengan comentarios utiles sin sobrecomentar codigo evidente. |

---

## Limitaciones Conocidas

- No hay parser SQL. Las consultas se construyen directamente con operadores C++.
- No hay transacciones, WAL, rollback ni control de concurrencia.
- No hay catalogo general de tablas e indices; el B+ Tree tiene metadatos propios, pero no existe un catalogo global del SGBD.
- No hay planner/catalogo: `IndexProbe` se construye manualmente en C++/CLI y requiere recibir el indice y la tabla.
- `DiskSorter` usa runs temporales persistidos, pero el resultado final se materializa como `RowCollection` en memoria.
- No existe eliminacion completa en B+ Tree con redistribucion/fusion; la consigna la considera opcional o bonus.
- `aqbrdb_demo` es reproducible y util para sustentacion, pero no es una aplicacion interactiva.

---

## Entregables Relacionados con la Consigna

Estado frente a los puntos principales del trabajo final:

| Requisito | Estado | Evidencia |
|-----------|--------|-----------|
| Storage Manager con archivos binarios | Cumplido | `DiskAccess`, `StorageEngine`, `DataPage`. |
| Paginas fijas de 4 KB | Cumplido | `kPageSize = 4096`. |
| Slot Directory | Cumplido | `PageMeta`, `SlotDescriptor`, operaciones de slot. |
| Buffer Pool configurable | Cumplido | `PagePool(poolSize, disk)`. |
| LRU obligatorio | Cumplido | `LRUEvictor`. |
| Pin, unpin y dirty bit | Cumplido | `PagePool::fetchPage`, `unpinPage`, `flushPage`. |
| B+ Tree integrado con Buffer Pool | Cumplido | Nodos leidos/escritos mediante `PagePool`. |
| Split de hojas e internos | Cumplido | Insercion recursiva y propagacion de splits. |
| Metadatos persistentes del indice | Cumplido | Pagina header del B+ Tree. |
| Volcano Model | Cumplido | Operadores `open`, `next`, `close` en scans, filtros, proyecciones, join e `IndexProbe`. |
| Selection y Projection | Cumplido | `FilterStep`, `ColumnPicker`. |
| Join | Cumplido | `JoinMatcher`. |
| External Merge Sort | Cumplido parcialmente | Runs temporales en disco y merge; resultado final materializado en memoria. |
| Uso de indice en consultas | Cumplido | `IndexProbe` puntual y por rango sobre tablas en memoria o persistentes; CLI y demo lo ejercitan. |
| Demo con 10,000 registros | Cumplido | `aqbrdb_demo`. |
| Informe PDF, diagramas y capturas | Pendiente | Debe prepararse como entregable final. |

---

## Convencion de Ramas Git

```text
main
├── feature/storage-engine
├── feature/buffer-pool-lru
├── feature/bplus-tree
├── feature/query-processor
├── feature/demo-final
└── fix/nombre-del-bug
```

Prefijos recomendados:

| Prefijo | Uso |
|---------|-----|
| `feat/` | Funcionalidad nueva. |
| `fix/` | Correccion de bugs. |
| `docs/` | Cambios de documentacion. |
| `test/` | Nuevas pruebas o correcciones de pruebas. |
| `refactor/` | Reorganizacion interna sin cambiar comportamiento. |

Ejemplos:

```text
feat(index): implementar split de nodos internos
test(query): agregar pruebas de IndexProbe
docs(readme): actualizar estado y roadmap
```

---

## Referencias Bibliograficas

1. Ramakrishnan, R. & Gehrke, J. *Database Management Systems*, 3rd ed. McGraw-Hill, 2003.
2. Graefe, G. *Volcano - An Extensible and Parallel Query Evaluation System*. IEEE TKDE, 1994.
3. Comer, D. *The Ubiquitous B-Tree*. ACM Computing Surveys, 11(2), 1979.
4. Silberschatz, A. et al. *Database System Concepts*, 7th ed. McGraw-Hill, 2019.
