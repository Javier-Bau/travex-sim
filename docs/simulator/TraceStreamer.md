# Streamer

Diseño y responsabilidades del streamer en `simulator/`.

## 1. Responsabilidad

Se encargará de mantener desacoplado el flujo de datos con la simulación y planificación dinámica. Tendrá cargada durante toda la ejecución el conjunto de BBs estáticos e irá leyendo poco a poco la información de ejecución dinámica. El formato de entrada es: 
```
[INFORMACIÓN DINÁMICA]
BB_EXEC bb_id
```
De esta manera, el streamer irá almacenando la información dinámica hasta que se encuentre con un BB_EXEC. En ese instante, mandará el bloque básico decodificado junto con la información dinámica al simulador.

Para añadir una futura compatibilidad con un formato de traza completamente estático, se añadirá en su momento un dato en BB_EXEC que será NUM_EJECUCIONES. El simulador lo recibirá y multiplicará la opción por NUM_EJECUCIONES, en caso de que estemos en STATIC_MODE.

## 2. Contrato con `DynamicScheduler`
Como se menciona brevemente en el apartado de responsabilidades, el streamer irá enviando información de BB en BB junto con la información dinámica asociada a ese BB a través de la función expuesta: `schedule(...)` y un método pull `next_block(...)` consumido por el bucle principal.

### 2.1. Validación de integridad (apertura y cierre)
- **Al abrir ambos binarios (`bb_table.bin` y `trace_cpuX.dyn.bin`):**
  - Verificar `MAGIC` (`"BBTB"` = `0x42544242` y `"REDY"` = `0x59444552`) y `VERSION`.
  - Comprobar que `bbtb.session_id == dyn.session_id` para evitar mezclar diccionarios estáticos y trazas de ejecuciones distintas.
- **Al alcanzar `REC_EOF`:**
  - Verificar que `TOTAL_BB_EXECS` coincide exactamente con el número de `REC_BB_EXEC` leídos (para detectar trazas truncadas) y que no quedan eventos dinámicos pendientes sin su `REC_BB_EXEC`.