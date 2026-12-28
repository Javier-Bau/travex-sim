# HITO 1

## Objetivos
1. Cerrar el contrato de datos y microinstrucciones.
2. Soportar las instrucciones necesarias para **Pathfinder**: `vleX`, `vseX`, `vadd`, `vsub`, `vmin`, `vslide1down`, `vslide1up` (y `vsetvl*`).
3. Implementar `StaticTranslator` (`translator/`).
4. Implementar el pipeline end-to-end base en `simulator/` (scheduler `Simple`).

## Resumen
Al completar este hito se dispondrá de un flujo funcional de extremo a extremo capaz de traducir el kernel de **Pathfinder** desde RAVE y simularlo secuencialmente ciclo a ciclo sin optimizaciones. Esto deja listo un baseline validado sobre el que introducir y comparar futuras optimizaciones del planificador y configuraciones. Las instrucciones escalares en este hito no están contempladas, el scheduler las ignorará por completo, aunque el translator y streamer las traten.

## Pruebas
- **`translator/` (completada):** Validación frente a la traducción manual de Pathfinder (`tests/pathfinder/rave_bb_analysis.json` -> `tests/pathfinder/rave_bb_translated.json`, resultados en `tests/pathfinder/analisis.md`).
- **`simulator/` (pendiente):** Ejecución end-to-end del pipeline base secuencial sobre la traza de Pathfinder.


# HITO 2

## Resumen
* Al completar este hito, se tendrá un planteamiento sobre que se hará con las instrucciones escalares, quizás permitir diferentes niveles de fidelidad, e.g. IPC configurable pero fijo para todas las instrucciones + detección de dependencias; quizás IPC para aritméticas e IPC para instrucciones de memoria....

* Uno de los objetivos más importantes será desacoplar el modelo de timming del planificador, para poder generar multiples planificaciones y luego probarlas con diferentes modelos de timming de manera sencilla.

* Por otro lado, se habrán implementado como mínimo los modelos de eviction: LRU, MRU, FIFO y LFU. Se realizarán tests con pathfinder.

* En cuanto al timing simulator, se planeará overlapping en el uso de las estructuras, es decir, que si el shuffler va a ser usado en los ciclos 10 y 11 y una instrucción lo quiere usar en el ciclo 9 se le permita hacerlo. Para ello hay que modificar estructuras dentro del timing simulator (se me ocurre usar bitmask desde ciclo actual con 64 ciclos hacia adelante).

* Por último, en cuanto a DynamicScheduler, se contará con el planificador Simple ya implementado en el `HITO 1`, y se implementarán los planificadores: 
    * InOrder: Mantiene el orden estricto de las instrucciones, pero aplica las optimizaciones locales que no alteran el flujo, como por ejemplo, vmv -> VWR_TO_VWR, movimientos a REG para cuando se vaya a utilizar mucho ese vreg...

# HITO 3

## Resumen
Se plantea añadir la opción "Dirty-Aware" para que se priorice expulsar los que no hay que hacer wb antes. Por último, con ayuda del dynamic scheduler, se tendrá el EvictionPolicy OPT, que básicamente expulsaría el VWR no-pinned cuyo vreg tarde más en volver a utilizarse (límite superior teórico).

* Por último, en cuanto a DynamicScheduler, se contará con el planificador Simple e InOrder ya implementado en los hitos 1 y 2, y se implementará el planificador: 
    * O3: Con modos de prioridad tipo:
        * Memory First: Trata de adelantar las instrucciones de memoria lo máximo posible, reservando un VWR para su insercción. **Propuestas a estudiar:** 
            * Mecanismo tipo reservar un único VWR a todas los loads y que cuando lleguen hacemos VWR_TO_VWR o incluso guardarlo en el VRF después? -> Sería importante garantizar que solo nos puede llegar una instrucción por ciclo, para que nos de tiempo a hacer time-multiplexing de los loads, quizás un buffer a la entrada?
            * Tratamos de todas las operaciones de arith que pasen por los VWR de paso unicamente? tipo que VWR esté integramente reservado para alojar instrucciones de memoria?

# HITO 4

## Resumen

¿Concurrencia entre Streamer, DynamicScheduler y TimingSimulator?