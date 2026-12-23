# Aclaraciones iniciales:

* **En cuanto a memoria:** Inicialmente encontramos un modelo de memoria simplificado parametrizable en el que lo único que tendremos en cuenta es la latencia especificada para un determinado tipo de acceso (indexed / strided / unit-stride). De esta manera, no es necesario contar con registros de dirección base de memoria etc.

* **En cuanto a máscaras:** Por otro lado, el modelo de mascaras actual será igualmente simplificado. Se va a modelar con una densidad de 1s para cada operación que genere una mascara y se guardará en el scheduler la densidad actual de la v0.t.

# Formato de Traza Dinámica (`trace_cpuX.dyn.bin`)

Flujo binario secuencial alineado a palabras de **32 bits**. Cada registro comienza con una cabecera de 32 bits donde los 8 bits superiores identifican el tipo de evento (`TYPE`) y los bits inferiores contienen el payload o datos.

```c
enum {
	REC_HEADER = 1, // 0x01: Cabecera autodescriptiva al inicio del fichero 
	REC_BB_EXEC, 
	REC_VTYPE, 
	REC_SCALAR,
	REC_MASK,
	REC_EOF = 255
};
````
## 1. `REC_HEADER` (16 bytes - 4 palabras de 4 bytes)

Registro único al inicio del fichero (`offset 0x00`). Permite validar la integridad del archivo, la vinculación con el diccionario estático de BBs y la configuración arquitectónica con la que se grabó.

| **Palabra** | **Offset** | **Bits**  | **Campo**    | **Descripción**                                                                                                 |
| ----------- | ---------- | --------- | ------------ | --------------------------------------------------------------------------------------------------------------- |
| **W0**      | `0x00`     | `[31:0]`  | `MAGIC`      | Firma ASCII `"REDY"` (`0x59444552` en Little-Endian).                                                           |
| **W1**      | `0x04`     | `[31:24]` | `TYPE`       | Identificador `REC_HEADER` (`0x01`).                                                                            |
|             |            | `[23:16]` | `VERSION`    | Versión del formato binario (inicial: 0x1).                                                                     |
|             |            | `[15:0]`  | `VLEN_BITS`  | `VLEN` en bits usado en QEMU (Max: 16384).                                                                      |
| **W2**      | `0x08`     | `[31:24]` | `ELEN_BITS`  | Anchura máxima de elemento en bits (ej. `64`).                                                                  |
|             |            | `[23:16]` | `CPU_ID`     | Índice del hilo (`vcpu_index`, `0..255`). De normal no se usará, ni se dará soporte inicialmente a varios CPUs. |
|             |            | `[15:0]`  | `INIT_VTYPE` | Estado inicial del CSR `vtype` al arrancar el hilo (normalmente será `0x0100`, con `vill=1`).                   |
| **W3**      | `0x0C`     | `[31:0]`  | `SESSION_ID` | Identificador único (32 bits) compartido con `bb.json`, para evitar faults en simulación por bb.json erróneo.   |
## 2. `REC_BB_EXEC` (4 bytes)

Marca el cierre y envío de la ejecución dinámica de un bloque básico. Todos los eventos auxiliares (`REC_VTYPE`, `REC_SCALAR`, `REC_MASK`) que aparezcan **inmediatamente antes** pertenecen a este bloque básico.

| **[31:24]** | **[23:0]** |
| ----------- | ---------- |
| `TYPE`      | `BB_ID`    |

- **`TYPE` (8 bits):** Identificador `REC_BB_EXEC` (`0x02`).    
- **`BB_ID` (24 bits):** Índice único del bloque básico en el diccionario estático (`g_bb_nodes`). Soporta hasta $2^{24}$ (~16,7M) bloques únicos.

## 3. `REC_VTYPE` (4 bytes)

Se emite para cada `vsetvl*`.  

| **[31:24]** | **[23:9]** | **[8:0]** |
| ----------- | ---------- | --------- |
| `TYPE`      | `VL_B`     | `VTYPE`   |

- **`TYPE` (8 bits):** Identificador `REC_VTYPE` (`0x03`).
- **`VL_B` (15 bits):** Identifica el vl en bytes actual. Para el caso de mayor número de elementos: VLEN <= 16384 (bits), LMUL = 8, SEW = 8, necesitaríamos como máximo 16384 y 2^15 == 32768 (elementos). Por ende, se podrán representar todos los casos.
- **`VTYPE` (9 bits):** Valor bajo del CSR `vtype` (`vlmul[2:0]`, `vsew[5:3]`, `vta[6]`, `vma[7]`, y bit `vill`).
Optimización a valorar.

## 4. `REC_SCALAR` (12 bytes)

Registra el valor dinámico del operando escalar en las instrucciones vectoriales que dependen de él para determinar su patrón de ejecución o movimiento de datos (vslideup.vx, vslidedown.vx, vrgather.vx, vlse*, vsse*...). Este registro solo será mandado cuando el valor haya cambiado.

| **[31:24]** | **[23:0]** |
| ----------- | ---------- |
| `TYPE`      | `INSN_IDX` |

| **[63:0]** |
| ---------- |
| `VALUE`    |

- **`TYPE` (8 bits):** Identificador `REC_SCALAR` (`0x04`).    
- **`INSN_IDX` (24 bits):** Índice relativo de la instrucción de memoria dentro del bloque básico activo.    
- **`VALUE` (64 bits):** Valor del registro escalar.

**COSTE TOTAL:** Solo 2 benchmarks las ejecutan, más o menos supondría unos 100 MiB para lavaMD (large) y 6 MiB para matmul suponiendo vlse. SI no hay modelado de memoria como ahora mismo, en ninguno de los 12 benchmarks aparecería.

## 5. `REC_MASK` (4 bytes)

Todas las operaciones que generen una máscara en v0.t tendrán este registro asociado, por ende, no es necesario tener INSN_IDX. Se almacena como una densidad de máscara.

| **[31:24]** | **[23:0]** |
| ----------- | ---------- |
| `TYPE`      | `DENSITY`  |

- **`TYPE` (8 bits):** Identificador `REC_MASK` (`0x05`).    
- **`DENSITY` (24 bits):** Realmente se guarda el número de 1s, con vl luego se puede sacar la densidad o el número de 0s etc...

## 255. `REC_EOF` (12 bytes — 3 palabras de 32 bits)

Se escribe al cerrar el hilo en `plugin_exit`. Permite al simulador verificar que la traza no quedó truncada por falta de disco o interrupción prematura.

**W1:**

| [31:24] | [23:0]     |
| ------- | ---------- |
| `TYPE`  | `RESERVED` |
**W2,3:**

|[63:0] _(2 palabras de 32 bits)_|
|---|
|`TOTAL_BB_EXECS`|

- **`TYPE` (8 bits):** Identificador `REC_EOF` (`0xFF`).
- **`RESERVED` (24 bits):** Relleno a `0x000000`.    
- **`TOTAL_BB_EXECS` (64 bits):** Número total de registros `REC_BB_EXEC` emitidos por este hilo durante la ejecución.