# DynamicScheduler

Diseño y responsabilidades del planificador dinámico en `simulator/`.

## 1. Responsabilidad
- Materializar `AbstractUop` → `ConcreteUop` (y, **TEMPORALMENTE**, dejar pasar instrucciones escalares).
- Mantener el **estado actual de la VPU** y el contexto necesario (p. ej. estado de VWRs, `vsetvl`/LMUL, ventana de operaciones).
- Ser **agnóstico del timing**: no avanza el reloj global ni modela latencias/colisiones ciclo a ciclo, simplemente coge el contexto actual y elige el mejor orden y combinación de instrucciones bajo su política de ordenación.

## 2. Jerarquía y configuración
- **Clase base abstracta (`DynamicScheduler`)**: encapsula la lógica interna detrás de una interfaz mínima.
- **Parámetros comunes (`config.yaml`)**: tamaño de ventana, granularidad en Shuffler, nº de VWR, política de expropiación y mecanismo de tratamiento de LMUL (FUTURO).
- **Políticas de expropiación (`EvictionPolicy`)**: interfaz separada (p. ej. `FIFO`, `LRU`) para desacoplar la selección de víctimas de VWR del algoritmo de planificación.

## 3. Contrato con `TraceStreamer`
- `TraceStreamer` entrega el flujo de una uop en una (`schedule(...)`), no por bloques completos.
- El scheduler acumula el contexto (de uops) internamente y decide cuando tratarlo (ordenarlo/quitar uops innecesarias...).
- Al finalizar la traza, el streamer debe notificar el fin de flujo (`flush()` o equivalente) para resolver contextos parciales pendientes.

## 4. Desacoplamiento de `TimingSimulator`
- Al no depender de latencias ni colas en tiempo real, el scheduler tiene que ser capaz de volcar un archivo intermedio de `ConcreteUop` para evaluarlo luego bajo distintas configuraciones de timing.
- **Fuera de alcance actual**: decisiones que dependan de congestión en tiempo real (p. ej. desviar un `SLIDE` a la VFU porque el Shuffler esté ocupado en un ciclo concreto), ya que acoplarían el planificador al timing.

## 5. Planificadores previstos (a fecha 14-12-2026)
- **`DNM` (Do Not Modify)**: Es el modelo base inicial, mantiene la secuencia tal cual entra, sin optimizaciones ni reúso/expropiación de VWR (asume que el registro no reside en VWR y lo tiene que mover siempre de VRF, obligando a luego moverlo desde VWR a VRF tras cada uop). No está pensado para ser eficiente ni realista, solo para asegurar un baseline.
