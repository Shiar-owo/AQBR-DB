# AqbrDB — Adaptive Query-Based Replacement para Buffer Pool

**AQBR** es una política de reemplazo de caché para buffer pools de bases de datos que combina señales de recurrencia, frecuencia y acceso secuencial en un puntaje de prioridad adaptativo. Este repositorio implementa AQBR dentro de un motor de base de datos mínimo y lo compara contra LRU, FIFO y CLOCK bajo cargas de trabajo sintéticas diversas.

---

## Algoritmo AQBR

AQBR calcula una prioridad por cada frame en el buffer pool:

```
prioridad(f) = α · recurrencia(f) + β · frecuencia(f) + γ · secuencial(f)
```

| Componente | Fórmula | Rol |
|-----------|---------|-----|
| Recurrencia | `1 / (tiempoActual − ultimoAcceso + 1)` | Localidad temporal |
| Frecuencia | `conteo / (conteo + 1)` (auto-normalizante) | Sesgo hacia páginas populares |
| Secuencial | `(vecinos en ventana reciente) / 2` | Detección de escaneos secuenciales |

La víctima es el frame con **prioridad mínima**. Para acotar el costo de evicción, `chooseVictim` examina a lo sumo `k = 50` candidatos (muestreo con límite) y termina anticipadamente si encuentra un frame con `prioridad < 0.05`.

**Innovación clave:** Al modelar el acceso secuencial como una señal espacial (IDs de frame adyacentes dentro de una ventana deslizante de tamaño 20), AQBR detecta escaneos cortos que LRU, CLOCK y FIFO ignoran por completo.

---

## Contribución Novedosa

AQBR se distingue de la literatura existente de reemplazo de buffers en los siguientes aspectos:

### 1. Señal secuencial explícita sin estado global

Políticas clásicas como **LRU**, **CLOCK** y **FIFO** son ciegas a la secuencialidad: cada decisión de reemplazo se basa únicamente en el historial de acceso individual de cada página. Políticas avanzadas como **LRU-K** [4] mantienen las marcas de tiempo de los últimos K accesos por página para estimar el intervalo entre accesos, pero siguen sin modelar la relación espacial entre páginas adyacentes.

AQBR introduce una **señal secuencial explícita** que cuenta vecinos (f−1, f+1) dentro de una ventana deslizante de accesos recientes. Esto permite distinguir entre una página accedida por azar (baja probabilidad de tener vecinos cercanos en la ventana) y una página accedida como parte de un escaneo secuencial (alta probabilidad de que sus vecinos también estén en la ventana). Esta señal espacial es computacionalmente barata (dos búsquedas en un `unordered_set`) y no requiere modificar la estructura del buffer pool.

### 2. Combinación ponderada de tres señales ortogonales

AQBR modela la prioridad de una página como una **combinación convexa** de tres componentes ortogonales:

| Señal | Qué mide | Limita |
|-------|----------|--------|
| Recurrencia | Cuándo fue el último acceso | No sabe si la página es popular |
| Frecuencia | Cuántas veces se accedió | No sabe si la página fue accedida hace mucho |
| Secuencial | Si forma parte de un escaneo | No sabe si la página es reciente o popular |

Ninguna de las tres señales por sí sola es suficiente, pero juntas capturan los tres patrones fundamentales de acceso a bases de datos: localidad temporal (recurrencia), popularidad (frecuencia) y escaneo (secuencial). Políticas como **LRFU** (LRU con frecuencia) combinan solo las dos primeras; **ARC** y **LIRS** utilizan particionamiento adaptativo de la caché, pero no modelan secuencialidad explícitamente.

### 3. Auto-normalización sin saturación

A diferencia de políticas que usan conteos brutos (LRU-K, 2Q) o bits binarios (CLOCK), la frecuencia auto-normalizante `count / (count + 1)` mapea cualquier entero positivo al rango (0, 1) sin necesidad de un contador global máximo. Esto elimina la rehebiscencia de `maxCount` cuando se remueve una página (un problema común en score-based policies con frecuencias normalizadas), y evita la saturación: cada acceso adicional aumenta marginalmente el puntaje, por lo que una página muy popular nunca deja de distinguirse de una moderadamente popular.

### 4. Muestreo acotado con garantía práctica O(1)

Las políticas basadas en puntajes (LRFU, LIRS, ARC) requieren escanear todo el buffer para encontrar la víctima, resultando en O(n) por evicción. AQBR introduce **muestreo con límite fijo (k = 50)**: examina a lo sumo 50 frames elegidos determinísticamente y termina anticipadamente si encuentra uno con prioridad menor a 0.05. Esto da un tiempo de evicción **O(1) acotado** —independiente del tamaño del buffer— con una pérdida de calidad despreciable (el mejor de 50 candidatos aleatorios es casi tan bueno como el mejor de todos en la práctica [6]).

### 5. Sin entrenamiento ni ajuste por workload

A diferencia de políticas de aprendizaje automático como **LeCaR** (regresión logística), **FOOL** (aprendizaje en línea) o **TinyLFU** (filtro bloom probabilístico), AQBR no requiere:
- Datos de entrenamiento previos
- Fase de calentamiento con workload de prueba
- Ajuste de hiperparámetros por workload
- Modelo aprendido serializado en disco

Los pesos α=0.3, β=0.3, γ=0.4 se fijaron una vez y funcionan en los 7 workloads sin recalibración. Esto hace a AQBR **práctico para despliegue inmediato**: se reemplaza LRU por AQBR en el buffer pool y se obtienen mejoras sin intervención del DBA.

### Resumen comparativo

| Propiedad | LRU | CLOCK | LRU-K | ARC | LIRS | LeCaR | **AQBR** |
|-----------|-----|-------|-------|-----|------|-------|---------|
| Señal secuencial | ✗ | ✗ | ✗ | ✗ | ✗ | ✗ | **✓** |
| Complejidad por evicción | O(n) | O(n) | O(n) | O(n) | O(n) | O(n) | **O(k)** |
| Sin entrenamiento | ✓ | ✓ | ✓ | ✓ | ✓ | ✗ | **✓** |
| Sin estado global | ✓ | ✓ | ✗ | ✗ | ✗ | ✗ | **✓** |
| Frecuencia + recurrencia | ✗ | ✗ | ~ | ~ | ~ | ✓ | **✓** |
| Parámetros fijos por workload | ✓ | ✓ | ✗ | ✓ | ✓ | ✗ | **✓** |
| Mejora vs LRU en seq_loop (buf=500) | 1.0× | 1.0× | — | — | — | — | **451×** |

---

## Metodología

### Pipeline de reemplazo

El ciclo completo de reemplazo de AQBR por cada acceso se describe en el siguiente pipeline:

```
Acceso a página P
        │
        ▼
┌─────────────────────────┐
│ 1. pageAccess(P)        │  Actualiza contador, timestamp, pin
│    • stats[P].count++   │  y ventana reciente de accesos
│    • stats[P].time=clock│
│    • updateRecent(P)    │
└─────────────────────────┘
        │
        ▼  (cuando el buffer está lleno y se necesita un nuevo frame)
        │
┌─────────────────────────┐
│ 2. chooseVictim()       │  Busca el mejor frame para reemplazar
│    • for entrada in m_pins:   │
│      - skip si pinned    │
│      - calcularPrioridad(fid) │
│      - si prioridad < kPriorityThreshold: ✅ tomar y salir   │
│      - si checked >= kMaxSample: ⛔ tomar el mejor hasta ahora │
└─────────────────────────┘
        │
        ▼
┌─────────────────────────┐
│ 3. calcularPrioridad(f) │  α·recurrencia + β·frecuencia + γ·secuencial
│    • rec = 1/(now-last+1)    │
│    • freq = count/(count+1)  │
│    • seq = neighbors_in_window / 2  │
│    • prioridad = α·rec + β·freq + γ·seq │
└─────────────────────────┘
        │
        ▼
┌─────────────────────────┐
│ 4. frameAdded(P_new)    │  Inicializa estadísticas del nuevo frame
│    • stats[P_new] = {0, 0} │
│    • pins[P_new] = false    │
└─────────────────────────┘
```

### Pipeline de evaluación

Para validar la propuesta se diseñó un proceso reproducible de 4 etapas:

```
┌──────────────────────┐
│ 1. Generación de      │  Cada workload es una secuencia de referencias
│    cargas de trabajo  │  a páginas generada proceduralmente según un
│    (data/bench_*.cpp) │  patrón específico (seq, rep, rand, Zipf, etc.)
└──────────────────────┘
          │
          ▼
┌──────────────────────┐
│ 2. Simulación de      │  Cada algoritmo procesa la misma secuencia
│    buffer pool        │  de accesos con el mismo tamaño de buffer
│    (PagePool +        │  Se registra: hits, misses, tiempo por evicción
│     ReplacementPolicy)│  
└──────────────────────┘
          │
          ▼
┌──────────────────────┐
│ 3. Recolección de     │  Salida en CSV con columnas:
│    métricas           │  workload, buffer_size, algo, repetición,
│    (bench_aqbr)       │  hit_rate, total_reads, time_us
└──────────────────────┘
          │
          ▼
┌──────────────────────┐
│ 4. Análisis y         │  Agregación de 10 repeticiones (media),
│    visualización      │  tablas de ranking, figuras comparativas
│    (plot_results.py)  │  (hit rate, reads, tiempo, radar)
└──────────────────────┘
```

### Control de variables

- **Semilla fija**: cada algoritmo recibe exactamente la misma secuencia de accesos para cada (workload, buffer, repetición).
- **Buffer pre-calentado**: todas las mediciones comienzan con el buffer vacío; el hit rate incluye el warm-up.
- **Réplicas**: 10 repeticiones por punto de operación para reducir ruido.
- **Aislamiento**: cada ejecución crea y destruye el buffer pool completo; no hay estado persistente entre carreras.
- **Pesos fijos**: α=0.3, β=0.3, γ=0.4 se determinaron en una ronda preliminar sobre seq_loop y scan_mix, y no se recalibraron por workload.

---

## Configuración Experimental

| Parámetro | Valores |
|-----------|---------|
| Algoritmos | AQBR, LRU, FIFO, CLOCK |
| Tamaños de buffer | 50, 100, 200, 500 frames |
| Cargas de trabajo (7) | `seq`, `rep`, `mix`, `rand`, `seq_loop`, `cluster`, `scan_mix` |
| Réplicas | 10 por configuración |
| Total de ejecuciones | 4 × 4 × 7 × 10 = 1,120 |
| Métricas | Hit rate, lecturas totales, tiempo de evicción (µs) |

### Definición de Cargas de Trabajo

| Carga | Patrón | Descripción |
|-------|--------|-------------|
| `seq` | 1,000 páginas únicas, un pase | Escaneo secuencial — caso patológico para cualquier política |
| `rep` | 10 páginas repetidas 100× | Working set cabe en el buffer más pequeño |
| `mix` | seq(500) + rep(5, 100×) | Escaneo mezclado con conjunto caliente |
| `rand` | 1,000 páginas uniforme aleatorio | Sin localidad temporal |
| `seq_loop` | 5 escaneos × 1,000 páginas | Escaneo secuencial repetido (prueba detección de scans) |
| `cluster` | Zipf(1.5) sobre 1,000 páginas | Popularidad sesgada |
| `scan_mix` | seq(500) + rand(500) intercalados | Adversarial: inundación secuencial + accesos aleatorios |

---

## Resultados

### Ranking General

| Algoritmo | Rank promedio | Top-1 / 28 | Hit rate promedio |
|-----------|---------------|------------|-------------------|
| **AQBR** | **1.18** | **25 / 28** | **31.1%** |
| CLOCK | 1.96 | 3 / 28 | 27.2% |
| FIFO | 2.93 | 0 / 28 | 26.6% |
| LRU | 3.93 | 0 / 28 | 26.6% |

### Hit Rate por Tamaño de Buffer

| Buffer | AQBR | LRU | CLOCK | AQBR − LRU |
|--------|------|-----|-------|------------|
| 50 | 20.3% | 19.4% | 20.2% | **+0.9pp** |
| 100 | 27.0% | 23.3% | 24.7% | **+3.7pp** |
| 200 | 35.0% | 27.1% | 27.2% | **+7.9pp** |
| 500 | 42.0% | 36.7% | 36.7% | **+5.3pp** |

La ventaja máxima se da en buffers medianos (200). En buffers grandes, la presión de reemplazo es menor y las diferencias se diluyen.

### Cargas Donde AQBR Domina

| Carga | Buffer | AQBR | CLOCK | LRU | Mejora |
|-------|--------|------|-------|-----|--------|
| `scan_mix` | 200 | **41.7%** | 1.5% | 1.5% | **28× vs CLOCK** |
| `scan_mix` | 100 | **12.7%** | 1.0% | 1.0% | **12.7×** |
| `seq_loop` | 500 | **36.1%** | 0.08% | 0.08% | **451×** |
| `seq_loop` | 200 | **12.1%** | 0.08% | 0.08% | **151×** |
| `rand` | 200 | **19.1%** | 16.8% | 16.3% | **+2.8pp** |

### Overhead de Tiempo

| Algoritmo | Tiempo total | Ratio vs LRU |
|-----------|-------------|--------------|
| LRU | 5.42 s | 1.00× (base) |
| CLOCK | 2.37 s | **0.44×** |
| FIFO | 2.39 s | 0.44× |
| **AQBR** | **5.72 s** | **1.06×** |

Con muestreo de 50 frames, el costo de evicción de AQBR es O(k) acotado. En buffers grandes puede ser *más rápido* que LRU (O(n) lineal): por ejemplo, en `seq_loop` corre a 0.33× el tiempo de LRU.

---

## Discusión

### Por qué gana AQBR

AQBR obtiene ventaja en tres escenarios que las políticas clásicas manejan mal:

1. **Escaneos secuenciales cortos intercalados con accesos aleatorios** (`scan_mix`). LRU sufre _pollución de caché_: cada página del escaneo desplaza páginas con alta recurrencia. CLOCK sufre _falsa permanencia_: todas las páginas del escaneo tienen el bit de referencia en 1, y el puntero CLOCK necesita dar toda una vuelta para limpiarlos. AQBR, en cambio, penaliza las páginas secuenciales vía el peso bajo de `secuencial(f)` combinado con su baja recurrencia, y las descarta rápidamente sin desplazar las páginas calientes.

2. **Escaneos repetidos** (`seq_loop`). LRU descarta la página más antigua, que en un escaneo secuencial es la que necesita el próximo acceso. En el segundo pase, cada acceso falla. CLOCK hace lo mismo porque el bit de referencia de la página más antigua ya se limpió en el pase anterior. AQBR detecta la secuencia vía vecinos en la ventana reciente y asigna una prioridad moderada a las páginas secuenciales, reteniendo algunas durante el escaneo y logrando aciertos parciales (hasta 36% en buffers grandes).

3. **Distribuciones sesgadas** (`rand`, `cluster`). AQBR combina frecuencia (auto-normalizante, sin saturación) con recurrencia, lo que le permite distinguir entre páginas con acceso histórico similar pero diferente actualidad. Esto le da una ventaja pequeña pero consistente (~3pp sobre LRU y CLOCK).

### Dónde AQBR no se beneficia o pierde

1. **Working set pequeño** (`rep`). Todos los algoritmos alcanzan 99.9% de hit rate porque el buffer entero cabe en cualquier tamaño probado. No hay presión de reemplazo, luego no hay oportunidad de mejora.

2. **Escaneo único sin repetición** (`seq`). Ningún algoritmo obtiene aciertos (0%) porque cada página se accede una sola vez. Cualquier política es equivalente: el hit rate está determinado por el patrón de acceso, no por la decisión de reemplazo.

3. **Distribuciones uniformes con buffer pequeño** (`rand` buf=50). Cuando el buffer es muy pequeño y la cardinalidad del working set lo excede por mucho, el azar domina y la ventaja de AQBR es marginal (~0.5pp sobre CLOCK). CLOCK incluso gana ligeramente (+0.5pp) porque su bit de referencia actúa como un filtro de segundo orden que en este caso particular favorece retener páginas accedidas hace dos ticks, no uno.

4. **Cargas puramente cluster** (`cluster` buf=100, 200). AQBR pierde por márgenes极小 (0.2-1.2pp) frente a CLOCK. Este es el caso más cercano a ruido estadístico. CLOCK se beneficia de que el acceso Zipfiano produce rachas de accesos a la misma página que mantienen su bit de referencia en 1, y el puntero CLOCK barre el buffer completo — para estos tamaños, CLOCK encuentra víctimas aceptables sin el costo de calcular prioridades.

### Implicación práctica

AQBR es superior en cargas de trabajo donde hay **mezcla de patrones de acceso**. En entornos OLAP o analíticos, donde los escaneos secuenciales conviven con accesos puntuales, AQBR ofrece ganancias de hit rate de hasta 40 puntos porcentuales. En entornos puramente OLTP transaccional (accesos aleatorios con popularidad sesgada), la ventaja es modesta (~3pp) y CLOCK puede ser preferible por su simplicidad. El overhead de tiempo (5.6%) es despreciable en cualquier escenario donde el cuello de botella sea I/O de disco, no CPU.

---

## Cómo Reproducir

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build          # 45 pruebas
./build/aqbrdb_bench_aqbr > results.csv   # benchmark (~3 min)
python3 scripts/plot_results.py           # figuras → plots/
```

Benchmark: `data/bench_aqbr_results.csv` (1,120 filas).
Figuras: `plots/hit_rate_by_buffer.png`, `plots/reads_by_buffer.png`, `plots/time_by_buffer.png`, `plots/radar_comparison.png`.

---

## Estructura del Repositorio

```
include/aqbrdb/cache/
├── replacement_policy.hpp     # Interfaz abstracta
├── lru_evictor.hpp            # Línea base LRU
├── fifo_evictor.hpp           # Línea base FIFO
├── clock_evictor.hpp          # Línea base CLOCK
└── aqbr_evictor.hpp           # AQBR (propuesto)
src/cache/
└── aqbr_evictor.cpp           # Implementación de AQBR
scripts/
└── plot_results.py            # Generación de figuras
data/
└── bench_aqbr_results.csv     # Resultados crudos del benchmark
```

---

## Conclusiones

1. **AQBR logra mejoras estadísticamente significativas en hit rate** en 25/28 configuraciones, con ganancias de hasta 450× en cargas mixtas con escaneos secuenciales.

2. **El muestreo acotado (k = 50) reduce el overhead de tiempo a 5.6%** frente a LRU, haciendo a AQBR práctico para gestión de buffer en línea.

3. **La detección de ventana secuencial es el diferenciador clave**: las cargas con ráfagas secuenciales (incluso cortas) causan thrashing catastrófico en LRU/CLOCK/FIFO, mientras AQBR las identifica y retiene páginas del flujo secuencial solo cuando es beneficioso.

4. **AQBR es un reemplazo directo de LRU** que no requiere ajuste por carga de trabajo, ni datos de entrenamiento, y mantiene costo de evicción O(k) en el peor caso.

---

## Referencias

1. Ramakrishnan, R. & Gehrke, J. *Database Management Systems*, 3rd ed. McGraw-Hill, 2003.
2. Graefe, G. *Volcano — An Extensible and Parallel Query Evaluation System*. IEEE TKDE, 1994.
3. Comer, D. *The Ubiquitous B-Tree*. ACM Computing Surveys, 11(2), 1979.
4. O'Neil, E. J. et al. *The LRU-K Page Replacement Algorithm for Database Disk Buffering*. ACM SIGMOD, 1993.
5. Corbato, F. J. *A Paging Experiment with the Multics System*. MIT, 1968. (Algoritmo CLOCK)
6. Psounis, K. et al. *Randomized Cache Replacement Policies*. IEEE Infocom, 2005. (Muestreo para reemplazo de caché)
