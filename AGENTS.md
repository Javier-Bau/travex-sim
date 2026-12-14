# AGENTS.md — TRAVEX

Guía rápida de contexto, arquitectura y convenciones para trabajar en este repositorio.

## 1. Estructura del repositorio
- `common/include/travex/`: Contratos compartidos entre módulos (`bb_types.hpp`, `isa_uops.hpp`). Es la fuente de verdad de los tipos.
- `translator/`: Traductor estático de JSON de RAVE a µInstrucciones abstractas (`AbstractUop`).
- `simulator/`: Simulador dirigido por trazas (`TraceStreamer`, `DynamicScheduler`, `TimingSimulator`).
- `rave-ext/`: Submódulo del perfilador RAVE extendido.
- `tests/`: Casos de prueba y validación (p. ej. `tests/pathfinder/`).
- `docs/`: Documentación de diseño y planificación:
  - `docs/common/Microinstrucciones.md`: Floorplan, restricciones HW y definición de µOps abstractas/concretas.
  - `docs/common/ObjetivosSimulador.md`: Objetivos DSE, métricas y contención de recursos a modelar.
  - `docs/common/PlanTrabajo.md`: Hitos de desarrollo.
  - `docs/simulator/DynamicScheduler.md`: Diseño y responsabilidades del planificador dinámico.
  - `docs/AIUsage.md`: Política de uso de IA en el TFG.

## 2. Reglas de arquitectura (no romper)
- **`translator/`**: 100% agnóstico de los parámetros microarquitectónicos (`K`, nº de VWRs, políticas de reemplazo, latencias).
- **`TraceStreamer`**: Empaqueta entradas dinámicas con el flujo estático sin reordenar ni optimizar.
- **`DynamicScheduler`**: Materializa `AbstractUop` → `ConcreteUop` según `config.yaml` y el estado dinámico. **Nunca** avanza el reloj global ni contabiliza ciclos.
- **`TimingSimulator`**: Avanza el reloj ciclo a ciclo, respeta dependencias y conflictos estructurales, y acumula métricas (`stats.json`).
- **Numeración de registros (RAVE)**: `0–31` GPR, `32–63` FPR, `64–95` VRF (`VREG_OFFSET = 64`).

## 3. Convenciones
- **C/C++**: Estándar C++17 (`-std=c++17 -Wall -Wextra`), nombres de archivos y símbolos en `snake_case`.
- **`docs/`**: Carpetas en minúsculas (`snake_case`) y archivos en `PascalCase`.
- **Commits**: Prefijos tipo `feat:`, `fix:`, `docs:`, `test:`, `chore:` (con ámbito opcional, p. ej. `fix(translator): ...`).
- **Idioma**: Código e identificadores en inglés; documentación y comentarios en inglés de forma consistente.

## 4. Compilación y validación
- **Translator**:
  ```bash
  cd translator && make
  ./build/translator ../tests/pathfinder/rave_bb_analysis.json ../tests/pathfinder/rave_bb_translated.json
  ```
- **Nota**: Comprobar siempre que `make` compila sin nuevos warnings antes de dar una tarea por terminada.
