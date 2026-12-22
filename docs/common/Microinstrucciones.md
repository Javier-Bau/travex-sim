# Floorplan:

![[Pasted image 20261127011523.png]]
# Restricciones impuestas por el hardware:

- Desde VFU\[i\] se puede acceder a datos desde R o VWR.  
- ¿Se puede usar el shuffler en VWR_TO_VWR? Si
- Se puede escribir en memoria desde VWR y en VWR desde memoria. (Hay que garantizar coherencia en los registros arquitectonicos igualmente con WB)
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
- Se tiene que poder elegir la política de remplazo etc en `config.json` y **NO** se encarga de avanzar un reloj global o contabilizar nada. Eso lo delega en TimingSimulator.
- **TimingSImulator:** Simula la ejecución ciclo a ciclo de las instrucciones, respentando dependencias, conflictos estructurales y acumulando las métricas necesarias para la evaluación.

# MicroInstrucciones (modificado a 15-12-2026):

**Abstractas:**
- LOAD (dest_vreg, tipo_acceso, masked)
- STORE (src_vreg, tipo_acceso, masked)
- EXEC (op, dst, src1, src2, src3, masked)
- SLIDE (modo, vd, vsrc, offset, masked)ç
- ¿MOVE? TODO: NO TENIDO EN CUENTA AÚN
- VSETVL
- MASK_OP (Sin definir por el momento)

**Concretas:**
- MEM_TO_VWR (dest_vreg, dest_vwr, tipo_acceso, masked, densidad)
- VWR_TO_MEM (src_vreg, src_vwr, tipo_acceso, masked, densidad)
- VRF_TO_VWR (src_vreg, dest_vwr, masked, densidad, mode, payload) 
    * Mode: BYPASS, SHIFT_UP, SHIFT_DOWN, TILE_FIRST, REPEAT_PREFIX;
    * payload: Para TILE_FIRST,REPEAT_PREFIX, payload E {1,2,4,8,16,32}. Para SHIFT_UP, SHIFT_DOWN, payload E {0...32}. Para BYPASS payload es innecesario.
    * Densidad únicamente para cuando sew == granularity y masked.
- VWR_TO_VRF (src_vwr, dst_vreg)
- VWR_TO_REG (src_vwr, dst_reg, offset)
- REG_TO_VWR (src_reg, dst_vwr, masked, densidad)
- REG_TO_REG (src_reg, dst_reg) -> We would be able to reach only some regs from some other ones. This move implies bypass on every component of the VFU involved into this movement.
- VWR_TO_VWR (src_vwr, dst_vwr, masked, densidad, mode, payload) 
- VFU_EXEC (op, dst, src1, src2, src3, masked, densidad) -> tanto src como dst pueden ser vwr o reg_id. El hecho de tomar vwr\[i-1\] etc viene definido por la OP y el estado dinámico en si.
- FORMATTER_EXEC (op, dst) -> En función de la op lee unos registros u otro, lo necesita saber TimingSimulator, pero como es algo fijo no lo pasamos como argumento de la uop.
- VSETVL
- MASK_OP

# Floorplan con microinstrucciones:

![[Screenshot_20261127_125842_Samsung Notes (1).jpg]]

# Ejemplo traducción abstracta pathfinder
## KERNEL Pathfinder:
```
-- BB #3115
vsetvli a5, a5, e32, m1, ta, ma
-- Código escalar
vle32.v v1, (a3)
-- Código escalar
-- BB #3116
vslide1up.vx v4,v1,t1
vle32.v v2,(a1)
vslide1down.vx v3,v1,a2
vmin.vv v1,v1,v4
vmin.vv v1,v1,v3
vadd.vv v1,v2,v1
vse32.v v1,(a3)

```

## Traducción propuesta:
```
VSETVLI
-- vle32.v v1, (a3)
LOAD 65, unit

-- vslide1up.vx v4,v1,t1
SLIDE SLIDE_DOWN 68, 65, 1

-- vle32.v v2,(a1)
LOAD 66, unit

-- vslide1down.vx v3,v1,a2
SLIDE SLIDE_UP 67, 65, 1

-- vmin.vv v1,v1,v4
EXEC OP_MIN, 65, 65, 68

-- vmin.vv v1,v1,v3
EXEC OP_MIN, 65, 65, 67

-- vadd.vv v1,v2,v1 
EXEC OP_ADD, 65, 66, 65

-- vse32.v v1,(a3)
STORE 65, unit
```