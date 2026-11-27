# Floorplan:

![[Pasted image 20261127011523.png]]
# Restricciones impuestas por el hardware:

- Desde VFU\[i\] se puede acceder a datos desde R o VWR.  
- ¿Se puede usar el shuffler en VWR_TO_VWR?
- Se puede escribir en memoria desde VWR y en VWR desde memoria, ¿pasando por el shufler?. (Hay que garantizar coherencia en los registros arquitectonicos igualmente con WB)
- No es obligatorio que la VFU escriba en R3, puede escribir directamente en VWR.
- Se puede hacer flujo VWR -> Shuffler -> VWR.
- La VFU_OP ∈ {OP_ADD, OP_SUB, OP_MIN, OP_MAX, OP_CMP, OP_LOGIC(xor...), OP_SHIFT}
# Esquema del entorno:

![[esquema 1.png]]
# División de responsabilidades:

- **Traductor:** Convierte instrucciones RVV de cada bloque básico (json) en secuencias de microinstrucciones, 100% agnóstica de los parametros microarquitectónicos (K, nº VWR...).
- **TraceStreamer:** Empaquetar entradas dinámicas con el flujo estático correspondiente y pasarselo al planificador. SIn tomar decisiones de orden ni movimientos "optimizados".
- **DynamicScheduler:** Materializa las micro operaciones abstractas en micro operaciones físicas concretas adaptadas a la configuración del hardware y contexto actual (registros en VWR...). Posibles optimizaciones que puede aplicar:
	- Mover un vreg a RX
	- Escribir en VWR desde memoria directamente. (Y su contrario).
	- Mantener un registro en VWR y hacer WB de otros para liberar huecos.
- Se tiene que poder elegir la política de remplazo etc en `config.yaml` y **NO** se encarga de avanzar un reloj global o contabilizar nada. Eso lo delega en TimingSimulator.
- **TimingSImulator:** Simula la ejecución ciclo a ciclo de las instrucciones, respentando dependencias, conflictos estructurales y acumulando las métricas necesarias para la evaluación.

# MicroInstrucciones propuestas:

**Abstractas:**
- MEM_TO_VRF (dest_vreg, tipo_acceso)
- VRF_TO_MEM (src_vreg, tipo_acceso)
- VRF_TO_VWR (src_vreg)
- VWR_TO_VRF (dst_vreg)
- VFU_EXEC (op, dst, src1, src2, src3)
- VSETVL Simplemente para saber cual es la posición de posible un cambio de type/vl y asociarlo a la traza dinámica.

**Concretas:**
- MEM_TO_VRF (dest_vreg, tipo_acceso)
- VRF_TO_MEM (src_vreg, tipo_acceso)
- MEM_TO_VWR (dest_vreg, dest_vwr, tipo_acceso)
- VWR_TO_MEM (dest_vreg, dest_vwr, tipo_acceso)
- VRF_TO_VWR (src_vreg, dest_vwr, dist)
- VWR_TO_VRF (src_vwr, dst_vreg, dist)
- VWR_TO_REG (src_vwr, dst_reg, offset)
- REG_TO_VWR (src_reg, dst_vwr)

- VWR_TO_VWR (src_vwr, dst_vwr, dist)

- VFU_EXEC (op, dst, src1, src2, src3)

- VSETVL
# Floorplan con microinstrucciones:

![[Screenshot_20261127_125842_Samsung Notes (1).jpg]]

# Ejemplo traducción abstracta pathfinder

* `vle32.v`
MEM_TO_VRF vx, unit

* `vmin.vv`
VRF_TO_VWR vx
VRF_TO_VWR vy
VFU_EXEC OP_MIN, vz, vx, vy, NULL
VWR_TO_VRF vz

* `vsetvl`
VSETVL

* `vslide1up.vx`
VRF_TO_VWR vx
VFU_EXEC OP_SLIDE1UP, vz, vx, SCALAR, NULL (Con SEW = 64b se haría en VRF_TO_VWR tras pasar por scheduler)
VWR_TO_VRF vz

* `vslide1down.vx`
VRF_TO_VWR vx
VFU_EXEC OP_SLIDE1DOWN, vz, vx, SCALAR, NULL
VWR_TO_VRF vz

* `vadd.vv`
VRF_TO_VWR     vy
VRF_TO_VWR     vx
VFU_EXEC OP_ADD, vz, vx, vy, NULL
VWR_TO_VRF     vz

* `vse32.v`
VRF_TO_MEM vz, unit