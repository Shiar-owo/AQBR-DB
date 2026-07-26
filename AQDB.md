# AQBR – Adaptive Query-Based Replacement

## A Lightweight Adaptive Buffer Replacement Strategy for Educational Database Systems

---

# 1. Descripción del Proyecto

AQDB es un Mini Sistema Gestor de Base de Datos (Mini-SGBD) desarrollado en C++ cuyo objetivo es implementar los componentes fundamentales de un motor de bases de datos e incorporar un nuevo algoritmo de reemplazo de páginas denominado:

> **AQBR (Adaptive Query-Based Replacement)**

AQBR es una política ligera de administración del Buffer Pool que combina:

* Recencia de acceso
* Frecuencia de acceso
* Comportamiento secuencial observado

para decidir qué páginas deben permanecer en memoria.

El objetivo científico del proyecto es evaluar si una política adaptativa y de bajo costo puede mejorar el rendimiento respecto a algoritmos clásicos como:

* FIFO
* LRU
* CLOCK

manteniendo una implementación simple y adecuada para un Mini-SGBD educativo.

---

# 2. Motivación

En cualquier SGBD moderno, el Buffer Manager es uno de los componentes más importantes.

Acceder a disco es lento.

Por ello, las páginas más utilizadas permanecen en memoria.

Cuando el Buffer Pool está lleno, el sistema debe decidir:

> ¿Qué página eliminar?

Los algoritmos tradicionales utilizan una única característica:

| Algoritmo | Criterio           |
| --------- | ------------------ |
| FIFO      | Orden de llegada   |
| LRU       | Último acceso      |
| CLOCK     | Aproximación a LRU |

Sin embargo:

* LRU funciona bien con reutilización.
* CLOCK funciona bien con buffers grandes.
* FIFO puede degradarse rápidamente.

No existe una política óptima para todos los escenarios.

AQBR propone una política ligera que combina múltiples características del acceso a páginas para tomar mejores decisiones.

---

# 3. Aporte Científico

El aporte del proyecto es AQBR.

AQBR propone:

> Una política de reemplazo basada en una prioridad dinámica calculada utilizando recencia, frecuencia y patrones secuenciales observados durante la ejecución.

Cuando el Buffer está lleno:

```text
Calcular prioridad de todas las páginas

↓

Seleccionar menor prioridad

↓

Reemplazar
```

AQBR no cambia entre LRU, CLOCK o FIFO.

AQBR es una política nueva.

---

# 4. Hipótesis

Se plantea la siguiente hipótesis:

> AQBR incrementa el Buffer Hit Ratio y reduce el número de accesos a disco respecto a FIFO, obteniendo un comportamiento comparable o superior a LRU y CLOCK bajo cargas de trabajo mixtas, manteniendo una implementación ligera.

---

# 5. Arquitectura

```text
                    SQL

                     │

              Query Parser

                     │

             Query Executor

                     │

             Buffer Manager

                     │

          +-------------------+
          | AQBR Policy       |
          +-------------------+

                     │

              Buffer Pool

                     │

            Storage Manager

                     │

               Data Files
```

AQBR modifica únicamente el componente de reemplazo.

Todo el resto del SGBD permanece igual.

---

# 6. Módulos

## 6.1 Storage Manager

Responsabilidades:

* manejo de archivos
* lectura de páginas
* escritura de páginas
* administración de registros

---

## 6.2 Buffer Manager

Responsabilidades:

* fetchPage()
* pinPage()
* unpinPage()
* flushPage()
* replacePage()

Cuando el Buffer se llena:

```cpp
victim = AQBR.selectVictim();
```

---

## 6.3 AQBR Policy

Responsabilidades:

* registrar accesos
* detectar secuencialidad
* calcular prioridad
* seleccionar víctimas

---

## 6.4 Statistics Manager

Registra:

* hits
* misses
* reemplazos
* lecturas
* escrituras
* tiempos

---

# 7. Estructura de Página en Memoria

```cpp
struct BufferFrame {

    int pageId;

    bool dirty;

    bool pinned;

    int accessCount;

    int lastAccessTime;

    double recencyScore;

    double frequencyScore;

    double sequentialScore;

    double priority;
};
```

---

# 8. Detección de Patrones

AQBR NO analiza SQL.

Analiza únicamente:

```text
Historial de páginas accedidas
```

Ejemplo:

```text
15
16
17
18
19
```

Patrón secuencial.

Ejemplo:

```text
15
200
3
80
500
```

Patrón aleatorio.

---

## Ventana Deslizante

```cpp
deque<int> recentPages;
```

Tamaño:

```text
20 accesos
```

---

# 9. Sequential Score

Se calcula observando la ventana.

Ejemplo:

```text
15
16
17
18
19
100
300
```

Transiciones:

```text
15→16 ✔

16→17 ✔

17→18 ✔

18→19 ✔

19→100 ✖

100→300 ✖
```

Resultado:

```text
4 / 6 = 0.67
```

Entonces:

```text
SequentialScore = 0.67
```

Rango:

```text
0 ≤ score ≤ 1
```

---

# 10. Recency Score

Similar a LRU.

```text
Recency

=

1 / (CurrentTime - LastAccess + 1)
```

Normalizado:

```text
0 ≤ score ≤ 1
```

---

# 11. Frequency Score

```text
Frequency

=

AccessCount / MaxAccessCount
```

Ejemplo:

```text
MaxAccess = 20

PageA = 10

Score = 10 / 20 = 0.5
```

---

# 12. AQBR Priority

La prioridad final:

```text
Priority

=

α × Recency

+

β × Frequency

+

γ × Sequentiality
```

Valores iniciales:

```text
α = 0.5

β = 0.3

γ = 0.2
```

---

# 13. Selección de Víctima

```cpp
victim = nullptr;

for(frame : buffer){

    score = calculate(frame);

    if(score < minScore)
        victim = frame;
}
```

Complejidad:

```text
O(BufferSize)
```

Con buffers pequeños:

```text
100 - 1000 páginas
```

es totalmente aceptable.

---

# 14. Pseudocódigo

```cpp
onPageAccess(page):

    page.accessCount++

    page.lastAccess = clock

    updateSequentialScore()

    page.priority =
        0.5*recency +
        0.3*frequency +
        0.2*sequential
```

---

# 15. Baselines

AQBR será comparado contra:

* FIFO
* LRU
* CLOCK

Implementados bajo la misma arquitectura.

---

# 16. Workloads

## Workload A: Secuencial

```text
1
2
3
4
5
6
7
8
```

Simula:

```sql
SELECT * FROM tabla;
```

---

## Workload B: Repetitivo

```text
20
20
20
20
20
20
```

Simula:

```sql
WHERE id = ?
```

---

## Workload C: Mixto

```text
1
2
3
100
2
3
101
4
5
102
```

---

## Workload D: Aleatorio

Generado mediante:

```cpp
rand()
```

---

# 17. Datasets

No se necesitan datasets reales.

Se generan secuencias sintéticas.

Ejemplo:

```text
10000 accesos
```

con:

* 60% secuenciales
* 20% repetitivos
* 20% aleatorios

Esto permite controlar los experimentos.

---

# 18. Métricas

## Hit Ratio

```text
Hits / Total Accesses
```

---

## Miss Ratio

```text
Misses / Total Accesses
```

---

## Disk Reads

```text
Número de páginas cargadas.
```

---

## Disk Writes

```text
Páginas dirty escritas.
```

---

## Replacement Count

```text
Número de reemplazos.
```

---

## Tiempo Promedio

```text
Tiempo total / consultas
```

Usar:

```cpp
std::chrono
```

---

## Sequential Detection Accuracy

Métrica propuesta.

```text
Patrones detectados correctamente
/
Patrones reales
```

---

# 19. Experimentos

Para cada algoritmo:

```text
FIFO
LRU
CLOCK
AQBR
```

Ejecutar:

```text
10 repeticiones
```

Cambiar:

```text
Buffer:
50
100
200
500 páginas
```

Registrar:

* Hit Ratio
* Tiempo
* Lecturas
* Escrituras

---

# 20. Tablas Esperadas

| Algoritmo | Hit Ratio | Reads | Writes | Time  |
| --------- | --------- | ----- | ------ | ----- |
| FIFO      | 0.65      | 3500  | 120    | 15 ms |
| LRU       | 0.78      | 2100  | 110    | 11 ms |
| CLOCK     | 0.76      | 2200  | 105    | 10 ms |
| AQBR      | 0.82      | 1800  | 100    | 9 ms  |

---

# 21. Gráficas

## Gráfica 1

Buffer Size vs Hit Ratio

---

## Gráfica 2

Buffer Size vs Disk Reads

---

## Gráfica 3

Workload vs Tiempo

---

## Gráfica 4

Sequentiality vs Performance

---

# 22. Justificación Científica

AQBR se inspira en:

* LRU (recencia)
* LFU (frecuencia)
* ARC (adaptación)
* LIRS (historial)
* Prefetching secuencial

Pero propone una política ligera y fácil de implementar orientada a Mini-SGBD educativos.

---

# 23. Limitaciones

* No utiliza aprendizaje automático.
* No predice accesos futuros.
* No optimiza consultas complejas.
* Está orientado a buffers pequeños.

---

# 24. Trabajo Futuro

* Aprendizaje automático.
* Predicción de páginas.
* Integración con el optimizador.
* Autoajuste de pesos.

---

# 25. Referencias

O'Neil et al. (1993). The LRU-K Page Replacement Algorithm.

Johnson & Shasha (1994). 2Q.

Megiddo & Modha (2003). ARC.

Jiang & Zhang (2005). LIRS.

Graefe (2011). Modern B-Tree Techniques.

