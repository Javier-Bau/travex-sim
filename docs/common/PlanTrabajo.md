# HITO 1

## Objetivos
1. Cerrar el contrato de datos y microinstrucciones.
2. Soportar las instrucciones necesarias para **Pathfinder**: `vleX`, `vseX`, `vadd`, `vsub`, `vmin`, `vslide1down`, `vslide1up` (y `vsetvl*`).
3. Implementar `StaticTranslator` (`translator/`).
4. Implementar el pipeline end-to-end base en `simulator/` (scheduler `DNT`).

## Resumen
Al completar este hito se dispondrá de un flujo funcional de extremo a extremo capaz de traducir el kernel de **Pathfinder** desde RAVE y simularlo secuencialmente ciclo a ciclo sin optimizaciones. Esto deja listo un baseline validado sobre el que introducir y comparar futuras optimizaciones del planificador y configuraciones. Las instrucciones escalares en este hito no están contempladas, el scheduler las ignorará por completo, aunque el translator y streamer las traten.

## Pruebas
- **`translator/` (completada):** Validación frente a la traducción manual de Pathfinder (`tests/pathfinder/rave_bb_analysis.json` -> `tests/pathfinder/rave_bb_translated.json`, resultados en `tests/pathfinder/analisis.md`).
- **`simulator/` (pendiente):** Ejecución end-to-end del pipeline base secuencial sobre la traza de Pathfinder.


# HITO 2

## Resumen
Se espera plantear que se hará con las instrucciones escalares, quizás permitir diferentes niveles de fidelidad, e.g. IPC configurable pero fijo para todas las instrucciones + detección de dependencias; quizás IPC para aritméticas e IPC para instrucciones de memoria.