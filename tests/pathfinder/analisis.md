# KERNEL Pathfinder:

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

# Traducción propuesta:
```
VSETVLI
-- vle32.v v1, (a3)
MEM_TO_VWR 65, unit
VWR_TO_VRF 65
-- vslide1up.vx v4,v1,t1
SLIDE SLIDE_UP 68, 65, t1?
-- vle32.v v2,(a1)
MEM_TO_VWR 66
VWR_TO_VRF 66
-- vslide1down.vx v3,v1,a2
SLIDE SLIDE_DOWN 67, 65, a2?
-- vmin.vv v1,v1,v4
VRF_TO_VWR 65
VRF_TO_VWR 68
VFU_EXEC OP_MIN, 65, 65, 68
VWR_TO_VRF 65
-- vmin.vv v1,v1,v3
VRF_TO_VWR 65
VRF_TO_VWR 67
VFU_EXEC OP_MIN, 65, 65, 67
VWR_TO_VRF 65
-- vadd.vv v1,v2,v1 
VRF_TO_VWR 66
VRF_TO_VWR 65
VFU_EXEC OP_ADD, 65, 66, 65
VWR_TO_VRF 65
-- vse32.v v1,(a3)
VRF_TO_VWR 65
VWR_TO_MEM 65, unit
```

# Traducción hecha por el translator:
```
VSETVL
MEM_TO_VWR 65, UNIT_STRIDE
VWR_TO_VRF 65

SLIDE SLIDE_UP 68, 65, 1

MEM_TO_VWR 66
VWR_TO_VRF 66

SLIDE SLIDE_DOWN 67, 65, 1

VRF_TO_VWR 65
VRF_TO_VWR 68
VFU_EXEC OP_MIN, 65, 65, 68
VWR_TO_VRF 65

VRF_TO_VWR 65
VRF_TO_VWR 67
VFU_EXEC OP_MIN, 65, 65, 67
VWR_TO_VRF 65

VRF_TO_VWR 66
VRF_TO_VWR 65
VFU_EXEC OP_ADD, 65, 66, 65
VWR_TO_VRF 65

VRF_TO_VWR 65
VWR_TO_MEM 65, UNIT_STRIDE
```

# Conclusiones temporales:
* Traducción correcta: Instrucciones vsetvli, vle.v, vslide1up, vslide1down, vop.vv, vse.v traducidas correctamente.
* No se confirma la traducción correcta de instrucciones vop.vx, vi, vf