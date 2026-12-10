# Objetivos del simulador
Se detalla en este documento cual es el proposito del simulador, que se busca analizar y que respuestas deseamos obtener.

## 1. Ámbito del simulador
`TRAVEX` es un simulador microarquitectónico dirigido por trazas diseñado para evaluar el rendimiento, la contención de recursos y la actividad física de la arquitectura **Rectangular Layout** ejecutando cargas de trabajo reales de RISC-V Vector (RVV 1.0).

No es un simulador funcional ni de nivel RTL (la corrección funcional y los valores de los datos ya los resuelve QEMU en `rave-ext`), sino una herramienta rápida de exploración que permite cuantificar compromisos entre unidades funcionales, número de VWRs, latencia y movimiento de datos antes de bajar a un modelo de simulación más comprometido.

## 2. Qué se busca analizar

### A. Desglose del tiempo de ejecución (*Cycle Breakdown*)
* **Cómputo útil vs. sobrecarga:** Separar los ciclos invertidos en aritmética pura, multiplicación iterativa y formateo.
* **Coste de mascaras:** Cuantificar la penalización real de tener escrituras obligatorias de 64 bits en los VWRs cuando se ejecutan operaciones enmascaradas (`v0.t`) o con colas parciales (`vl`) en `SEW < 64` (lectura previa de `old_dst` a `R1` + `MERGE_ELEMENT`). Evaluar si el peso de estas penalizaciones justifica añadir granularidad de escritura de 32 bits en los VWRs frente al diseño base de 64 bits.
* **Tráfico de movimiento de datos:** Medir el peso de las transferencias `VRF <-> VWR`, las pasadas del *Tile Shuffler* (`VWR <-> VWR`) y los accesos externos `L2 <-> VWR`.

### B. Eficiencia de la jerarquía `VRF <-> VWR`
* **Reuso temporal en VWRs:** Evaluar qué porcentaje de operandos ya residen en un VWR cuando los solicita una instrucción posterior (ahorrando accesos al VRF/SPM).
* **Presión y spills:** Contabilizar los desalojos forzosos (`VWR_TO_VRF`) de registros para las diferentes configuraciones: diferentes metodos de expropiación, mayor número de VWR...

### C. Contención en recursos compartidos
* **Cuello de botella en el Tile Shuffler:** Analizar los ciclos de espera debidos a que el Shuffler procesa un único comando por ciclo aunque existan múltiples VWRs independientes. (e.g.)
* **Bloqueo de VFUs en multiplicación:** Medir el impacto de que la multiplicación iterativa ocupe de forma exclusiva el sumador y los 4 registros locales (`R1..R4`), impidiendo el solapamiento de instrucciones en esa VFU. También medir la diferencia respecto a usar unidades de multiplicación dedicadas que tarden menos ciclos.

### D. Actividad física (Base para estimación de energía y área)
* Recoger contadores exactos de eventos (`stats.json`): Lecturas/escrituras en SRAM, pasadas del Tile Shuffler desglosadas por modo (`BYPASS`, `SHIFT_UP/DOWN`, `TILE_FIRST`, `REPEAT_PREFIX`), y accesos a L2.

### 3. Resultados esperados
* Se espera obtener una distribución especificación hw para la cual el rendimiento sea el máximo, no siendo compute bound, pero sin desperdiciar recursos. Básicamente encontrar el punto en el que el layout pasaría de compute bound a memory bound para un determinado modelo de memoria.