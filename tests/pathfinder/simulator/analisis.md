(Realizado a 23-12-2026 para `TraceStreamer` + `SimpleScheduler` + `FifoPolicy` con `num_vwrs = 3` y `shuffler_granularity = 32 bits`)

# KERNEL Pathfinder (AbstractUops de entrada):
```text
-- BB #3112 (equivalente a #3115)
VSETVL (vl=32, sew=e32, lmul=0, vta=1, vma=1, vill=0)
LOAD 65, UNIT_STRIDE

-- BB #3113 (equivalente a #3116)
SLIDE SLIDE_DOWN, 68, 65, 1
LOAD 66, UNIT_STRIDE
SLIDE SLIDE_UP, 67, 65, 1
EXEC OP_MIN, 65, 65, 68
EXEC OP_MIN, 65, 65, 67
EXEC OP_ADD, 65, 66, 65
STORE 65, UNIT_STRIDE
```

# Planificación esperada (`SimpleScheduler` + `FifoPolicy`, 3 VWRs):
Estado inicial de VWRs vacío (`VWR0=-`, `VWR1=-`, `VWR2=-`), cola FIFO vacía:

```text
-- BB #3112
VSETVL
-- LOAD 65: miss, VWR0 libre -> FIFO: [VWR0]
MEM_TO_VWR vreg=65 vwr=0 access=UNIT_STRIDE

-- BB #3113
-- SLIDE_DOWN vd=68, vs=65(VWR0): miss vd=68, VWR1 libre -> FIFO: [VWR0, VWR1]
VWR_TO_VWR vwr=0 vwr=1 mode=SHIFT_DOWN payload=1

-- LOAD 66: miss, VWR2 libre -> FIFO: [VWR0, VWR1, VWR2]
MEM_TO_VWR vreg=66 vwr=2 access=UNIT_STRIDE

-- SLIDE_UP vd=67, vs=65: sin libres, FIFO elige VWR1 (al estar VWR0 pinneado para el movimiento) -> FIFO: [VWR0, VWR2, VWR1]
VWR_TO_VRF vwr=1 vreg=68
VWR_TO_VWR vwr=0 vwr=1 mode=SHIFT_UP payload=1

-- EXEC MIN vd=65(VWR0), vs1=65(VWR0), vs2=68(miss): VWR0 pineado. vs2=68 necesita VWR -> FIFO elige VWR2 -> FIFO: [VWR0, VWR1, VWR2]
VWR_TO_VRF vwr=2 vreg=66
VRF_TO_VWR vreg=68 vwr=2 mode=BYPASS payload=0
VFU_EXEC alu=MIN dst=VWR0 src1=VWR0 src2=VWR2 src3=NONE

-- EXEC MIN vd=65(VWR0), vs1=65(VWR0), vs2=67(VWR1 hit) ya que estado FIFO = [VWR0(v65), VWR1(v67), VWR2(v68)]:
VFU_EXEC alu=MIN dst=VWR0 src1=VWR0 src2=VWR1 src3=NONE

-- EXEC ADD vd=65(VWR0), vs1=66(miss), vs2=65(VWR0):
--   vs1=66 necesita VWR (VWR0 es más antiguo y dirty -> VWR_TO_VRF v65, trae v66 a VWR0)
--   vs2=65 ahora es miss (VWR1 es más antiguo y dirty -> VWR_TO_VRF v67, trae v65 a VWR1)
--   dst=65 reutiliza VWR1 (hit)
VWR_TO_VRF vwr=0 vreg=65
VRF_TO_VWR vreg=66 vwr=0 mode=BYPASS payload=0
VWR_TO_VRF vwr=1 vreg=67
VRF_TO_VWR vreg=65 vwr=1 mode=BYPASS payload=0
VFU_EXEC alu=ADD dst=VWR1 src1=VWR0 src2=VWR1 src3=NONE

-- STORE 65: hit en VWR1
VWR_TO_MEM vreg=65 vwr=1 access=UNIT_STRIDE
```

# Planificación hecha por el simulator (`--debug`, 1ª iteración):
```text
[DEBUG][DYN_SCHED] VSETVL: vl=32, sew=e32, lmul=0, vta=1, vma=1, vill=0
[DEBUG][MAIN] BB id=3112 concrete_uops=2
[DEBUG][CONCRETE] [0] VSETVL
[DEBUG][CONCRETE] [1] MEM_TO_VWR vreg=65 vwr=0 access=UNIT_STRIDE
[DEBUG][MAIN] BB id=3113 concrete_uops=14
[DEBUG][CONCRETE] [0] VWR_TO_VWR vwr=0 -> vwr=1 mode=SHIFT_DOWN payload=1
[DEBUG][CONCRETE] [1] MEM_TO_VWR vreg=66 vwr=2 access=UNIT_STRIDE
[DEBUG][CONCRETE] [2] VWR_TO_VRF vwr=1 -> vreg=68
[DEBUG][CONCRETE] [3] VWR_TO_VWR vwr=0 -> vwr=1 mode=SHIFT_UP payload=1
[DEBUG][CONCRETE] [4] VWR_TO_VRF vwr=2 -> vreg=66
[DEBUG][CONCRETE] [5] VRF_TO_VWR vreg=68 -> vwr=2 mode=BYPASS payload=0
[DEBUG][CONCRETE] [6] VFU_EXEC alu=MIN dst=VWR0 src1=VWR0 src2=VWR2 src3=NONE
[DEBUG][CONCRETE] [7] VFU_EXEC alu=MIN dst=VWR0 src1=VWR0 src2=VWR1 src3=NONE
[DEBUG][CONCRETE] [8] VWR_TO_VRF vwr=0 -> vreg=65
[DEBUG][CONCRETE] [9] VRF_TO_VWR vreg=66 -> vwr=0 mode=BYPASS payload=0
[DEBUG][CONCRETE] [10] VWR_TO_VRF vwr=1 -> vreg=67
[DEBUG][CONCRETE] [11] VRF_TO_VWR vreg=65 -> vwr=1 mode=BYPASS payload=0
[DEBUG][CONCRETE] [12] VFU_EXEC alu=ADD dst=VWR1 src1=VWR0 src2=VWR1 src3=NONE
[DEBUG][CONCRETE] [13] VWR_TO_MEM vreg=65 vwr=1 access=UNIT_STRIDE
```

# Conclusiones temporales:
* **Coincidencia exacta:** `TraceStreamer`, `SimpleScheduler` y `FifoPolicy` generan exactamente la secuencia esperada de 14 `ConcreteUop`s en BB #3113 y 2 en BB #3112 (6200 BBs, 49600 ConcreteUops y 3100 VSETVL en la traza completa de Pathfinder).
* **Comportamiento FIFO con 3 VWRs:** El kernel usa 4 registros vectoriales (vreg 65, 66, 67, 68) sobre 3 VWRs, por lo que es normal observar evictions (`12400` evicciones `VWR_TO_VRF` y `9300` recargas `VRF_TO_VWR` en total). Además, al pinear VWR0, se ve como FIFO desaloja otros VWR por ser el más antiguo no pineado, respetando la política especificada de "pin".
