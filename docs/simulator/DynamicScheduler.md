# DynamicScheduler

Diseño y responsabilidades del planificador dinámico en `simulator/`.

## 1. Responsabilidad
- Materializar `AbstractUop` → `ConcreteUop` (y, **TEMPORALMENTE**, dejar pasar instrucciones escalares).
- Mantener el **estado actual de la VPU** y el contexto necesario (p. ej. estado de VWRs, `vsetvl`/LMUL, ventana de operaciones).
- Reordenar las uops en función de conflictos estructurales y de datos.
- Ser **agnóstico del timing**: no avanza el reloj global ni modela latencias/colisiones ciclo a ciclo, simplemente coge el contexto actual y elige el mejor orden y combinación de instrucciones bajo su política de ordenación. No es consciente de cuantos puertos, de cuales instrucciones se pueden solapar, de que instrucciones se pueden ejecutar a la vez...

## 2. Jerarquía y configuración
- **Clase base abstracta (`DynamicScheduler`)**: encapsula la lógica interna detrás de una interfaz mínima.
- **Parámetros comunes (`config.yaml`)**: tamaño de ventana, granularidad en Shuffler, nº de VWR, política de expropiación y mecanismo de tratamiento de LMUL (**FUTURO**).
- **Políticas de expropiación (`EvictionPolicy`)**: interfaz separada (p. ej. `FIFO`, `LRU`) para desacoplar la selección de víctimas de VWR del algoritmo de planificación. Funciones abstractas: 

## 3. Contrato con `TraceStreamer`
- `TraceStreamer` entrega el flujo de un DecodedBasicBlock en uno (`schedule(...)`).
- El scheduler almacena el contexto internamente y decide la unidad mínima a tratar (cuantas uop tiene en cuenta a la hora de ordenar/quitar uops...).

## 4. Desacoplamiento de `TimingSimulator`
- Al no depender de latencias ni colas en tiempo real, el scheduler tiene que ser capaz de volcar un archivo intermedio de `ConcreteUop` para evaluarlo luego bajo distintas configuraciones de timing.
- **Fuera de alcance actual**: decisiones que dependan de congestión en tiempo real (p. ej. desviar un `SLIDE` a la VFU porque el Shuffler esté ocupado en un ciclo concreto), ya que acoplarían el planificador al timing.

## 5. Planificadores previstos (a fecha 14-12-2026)
- **`InOrder`**: Emite las instrucciones en orden pero aplica optimizaciones en función de si un VREG está ya o no en VWR...

## [EXTRA] 6. División de responsabilidades en más detalle (EvictionPolicy vs DynamicScheduler)
Básicamente, por resumir, `EvictionPolicy` es completamente agnostico de las características microarquitónicas excepto de K (número de VWR). Este será el encargado de: mantener el estado de los VWR, con información como **pinned** (si se puede o no expulsar ese registro), **dirty** (si ese registro ha sido modificado), aunque este se marcará de manera preventiva al insertar un nuevo vreg en vwr por lo que también estarán a dirty los registros que antes de ser expulsados van a ser modificados (tendrán que ser pinned también); y **vreg idx** (el índice del registro vectorial arquitectónico). Expone 2 funciones importantes: 
* `allocate`, que básicamente recibe un vreg y su bit de dirty y devuelve el registro que ha sido expulsado (junto con otra información relevante como si este ha sido modificado), si es que se ha necesitado expulsar a algún registro. Si el registro estaba ya en algún VWR solo se actualizarán los datos (dirty se actualizará de la manera |= dirty_nuevo).
* `evict`, que recibe un vreg idx y, si este está en algún vwr será expulsado forzosamente (siempre y cuando no tenga el bit de pinned a 1). Esto sirve para delegar el control de la expulsión de registros vectoriales al DynamicScheduler (quizás se puede prescindir de esta función por no utilidad en el modelo actual).
Por último, es importante destacar que, cada algoritmo tendrá libertad para decidir que registros expulsa y bajo que medidas pero respetando siempre el valor de pinned.

En cuanto al `DynamicScheduler`: Este especificará las optimizaciones a aplicar que no tengan que ver con que registros se expulsen de los VWR's. Por poner algún ejemplo: si los slides se hacen en el shuffler, si podemos solapar instrucciones de memoria con escrituras a VRF, si operaciones de multiplicación se hacen en una unidad a parte o no...

**[IMPORTANTE]** El resultado del planificador es un resultado dinámico y estará acoplado a ciertos parametros microarquitectónicos como: 
* Granularidad del Shuffler.
* Número de VWR's.
* Qué operaciones se pueden hacer directamente en la VFU en un número de ciclos, sin necesidad de hacer un conjunto de movimientos alternativo. Es decir, el número y tipo de micro-ops que se realizarían para una multiplicación serían diferentes. 