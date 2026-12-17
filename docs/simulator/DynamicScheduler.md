# DynamicScheduler

Diseño y responsabilidades del planificador dinámico en `simulator/`.

## 1. Responsabilidad
- Materializar `AbstractUop` → `ConcreteUop` (y, **TEMPORALMENTE**, dejar pasar instrucciones escalares).
- Mantener el **estado actual de la VPU** y el contexto necesario (p. ej. estado de VWRs, `vsetvl`/LMUL, ventana de operaciones).
- Reordenar las uops en función de las dependencias de datos y la disponibilidad de VWRs ($K$), buscando adelantar cargas de memoria o minimizar spills.
- Ser **agnóstico del timing**: no avanza el reloj global ni modela latencias/colisiones ciclo a ciclo, simplemente coge el contexto actual y elige el mejor orden y combinación de instrucciones bajo su política de ordenación. No es consciente de cuantos puertos, de cuales instrucciones se pueden solapar, de que instrucciones se pueden ejecutar a la vez...

## 2. Jerarquía y configuración
- **Clase base abstracta (`DynamicScheduler`)**: encapsula la lógica interna detrás de una interfaz mínima.
- **Parámetros comunes (`config.json`)**: tamaño de ventana, granularidad en Shuffler, nº de VWR, política de expropiación, mecanismo de tratamiento de LMUL (**FUTURO**) y flag dirty_aware.
- **Políticas de expropiación (`EvictionPolicy`)**: interfaz separada (p. ej. `FIFO`, `LRU`) para desacoplar la selección de víctimas de VWR del algoritmo de planificación. Funciones abstractas: 
* `on_access(vwr_idx, is_insert)`
* `on_evict(vwr_idx)`
* `select_victim(vwrs, candidates)`

## 3. Contrato con `TraceStreamer`
- `TraceStreamer` entrega el flujo de un DecodedBasicBlock en uno (`schedule(...)`).
- El scheduler almacena el contexto internamente y decide la unidad mínima a tratar (cuantas uop tiene en cuenta a la hora de ordenar/quitar uops...). Si al final permitimos que la ventana de contexto sea mayor a un BB, entonces el streamer tiene que mandar un flush cuando se alcance REC_EOF.

## 4. Desacoplamiento de `TimingSimulator`
- Al no depender de latencias ni colas en tiempo real, el scheduler tiene que ser capaz de volcar un archivo intermedio de `ConcreteUop` para evaluarlo luego bajo distintas configuraciones de timing.
- **Fuera de alcance actual**: decisiones que dependan de congestión en tiempo real (p. ej. desviar un `SLIDE` a la VFU porque el Shuffler esté ocupado en un ciclo concreto), ya que acoplarían el planificador al timing.

## 5. Planificadores previstos (a fecha 17-12-2026)
Todos los planificadores tendrán wb cuando se expulse el vwr, no preventivamente.
- **`Simple`**: Emite las instrucciones en orden y no aplica ninguna optimización, únicamente delega en el EvictionPolicy la elección de qué vwr expulsamos...
- **`InOrder`**: Mantiene el orden estricto de las instrucciones, pero aplica las optimizaciones locales que no alteran el flujo.
- **`O3`**: Construye el grafo de dependencias sobre la ventana deslizante y aplica las mismas optimizaciones de movimiento que InOrder, pero además reordena instrucciones independientes según la estrategia configurada por flags.

## Parametros de optimización en `config.json` (Revisado a 17-12-2026)
* window_size: 1, o N (se miran las próximas N AbstractUops, tanto para el eviction como para el DAG de O3).
* priority_mode (solo aplica a O3, **POR REVISAR EN MÁS DETALLE EN EL HITO 3**):
    * MEMORY_FIRST (adelanta LOADs / MEM_TO_VWR para ocultar latencia L2).
    * REGISTER_PRESSURE (prioriza liberar VWRs / consumir datos ya residentes para minimizar spills).
    * CRITICAL_PATH (prioriza cadenas de instrucciones con más dependientes).
* dirty_aware: si el eviction priorizará expulsar los vwr que no haya que hacer escritura (0 por defecto)
* shuffler_granularity: tamaño de elementos a tratar desde el shuffler y en escritura en VWR (máscaras...)


## 7. División de responsabilidades en más detalle (EvictionPolicy vs DynamicScheduler)
Para evitar duplicar estado y facilitar la implementación de políticas como *Dirty-Aware* u `OPT`, la propiedad de los datos físicos se centraliza en `DynamicScheduler`, mientras que `EvictionPolicy` actúa únicamente como una **estrategia pura de selección de víctima**:

- **`DynamicScheduler` (Dueño del estado físico y las optimizaciones):**
  - Mantiene el vector `vwrs` con el estado real de los K registros de trabajo: **`vreg`** (índice del registro vectorial arquitectónico, `-1` si está libre), **`dirty`** (si ha sido modificado) y **`pinned`** (si está bloqueado y no puede ser expulsado).
  - Resuelve los hits y misses, actualiza `dirty` (`|= is_write`), gestiona `pin`/`unpin`, y filtra la lista de `candidates` válidos antes de pedir una víctima (excluyendo `pinned`, y si el modo *Dirty-Aware* está activo, restringiendo a los `!dirty` siempre que exista alguno).
  - Decide el desalojo forzado si fuera necesario (p. ej. para planificadores como *Simple*) y emite los movimientos físicos (`VRF_TO_VWR`, `VWR_TO_VRF`).
  - Calcula y pasa el vector `next_use_dist` si `ep->needs_lookahead()` devuelve `true` (`OPT`).
  - Aplica el resto de optimizaciones microarquitectónicas ajenas al reemplazo: si un `SLIDE` se realiza en el *Shuffler* o en el *Formatter* de la VFU, si se adelantan cargas de memoria respecto a escrituras a VRF, o si una multiplicación se ejecuta en una unidad dedicada o iterativa.

- **`EvictionPolicy` (Heurística de reemplazo pura):**
  - Es completamente agnóstica a la microarquitectura e incluso al registro arquitectónico almacenado en cada slot: solo conoce el número de VWRs (`num_vwrs`), los índices `0..K-1` y sus propios metadatos internos (orden LRU, puntero circular FIFO, contadores LFU o `next_use_dist` en `OPT`).
  - Se limita a escuchar los eventos `on_access` / `on_evict` y a devolver el índice ganador en `select_victim(vwrs, candidates)`.