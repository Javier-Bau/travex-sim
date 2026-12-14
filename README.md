# TRAVEX (Trace-driven RISC-V Vector Exploration)
Modular, trace-driven microarchitectural simulator for RISC-V Vector (RVV) experimental layout, enabling rapid Design Space Exploration (DSE) of Vector Working Registers (VWR), tile shufflers, and datapath topologies from compressed basic-block execution traces.

# Arquitectura
![Esquema de arquitectura de TRAVEX](docs/imgs/Esquema.png)

# Estructura (Provisional)
| Ruta | Contenido |
| --- | --- |
| `rave-ext/` | Submódulo: perfilador RAVE extendido. |
| `simulator/` | **Módulo nativo:** Simulador (`TraceStreamer`, `DynamicScheduler`, `TimingSimulator`). |
| `translator/` | **Módulo nativo:** Traductor a µInst abstractas. |
| `docs/` | Documentos y notas. |

# Clonar el repositorio y sus submódulos
```bash
git clone --recurse-submodules https://github.com/Javier-Bau/travex-sim.git
cd Profiling
```
Si ya lo clonaste sin submódulos:
```bash
git submodule update --init --recursive
```
Para actualizar los submódulos:
```bash
git submodule sync --recursive
git submodule update --init --recursive
# opcional: traer las últimas versiones de sus ramas
git submodule update --remote --merge
```
