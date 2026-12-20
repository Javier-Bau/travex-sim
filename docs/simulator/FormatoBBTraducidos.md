# Formato de BBs Traducidos (`bb_table.bin`)

`translator/` actúa como un frontend estático (encoder/lowerer) más que como un traductor completo: codifica el análisis de RAVE en el diccionario binario BBTB y realiza un lowering ligero de la ISA RVV hacia µOps abstractas, pudiendo descomponer instrucciones compuestas como MACC en múltiples µOps; delegando en el simulador todas las decisiones dependientes de la microarquitectura.

De momento, las instrucciones escalares o vectorales no soportadas no se almacenan, pero combiene darle una vuelta y tratar de adaptarlo al formato en el que decidamos tratar las instrucciones escalares (HITO 2). Quizás distinguir entre diferentes tipos de escalares etc..

## 1. Header (16 bytes fijos + nombre del binario)

Registro único al inicio del fichero (`offset 0x00`). Permite validar la integridad del archivo, la vinculación con la traza dinámica y la configuración arquitectónica con la que se grabó.

| **Palabra** | **Offset** | **Bits** | **Campo**      | **Descripción**                                                                                                |
| ----------- | ---------- | -------- | -------------- | -------------------------------------------------------------------------------------------------------------- |
| **W0**      | `0x00`     | `[31:0]` | `MAGIC`        | Firma ASCII `"BBTB"` (`0x42544242` en Little-Endian).                                                          |
| **W1**      | `0x04`     | `[31:0]` | `VERSION`      | Versión del formato binario (inicial: `0x1`).                                                                  |
| **W2**      | `0x08`     | `[31:0]` | `SESSION_ID`   | Identificador único (32 bits) compartido con `trace_cpuX.dyn.bin`, para evitar simular trazas con BBs erróneos.|
| **W3**      | `0x0C`     | `[31:0]` | `NUM_BBs`      | Número de bloques básicos únicos que hay en el diccionario.                                                    |
| **W4**      | `0x10`     | `[31:0]` | `BINARY_LEN`   | Longitud en bytes del nombre del binario (`BINARY`).                                                           |
| **-**       | `0x14`     | variable | `BINARY`       | Cadena `char[BINARY_LEN]` con el nombre del binario (sin terminador nulo `'\0'`).                               |

## 2. Datos (`NUM_BBs` bloques básicos secuenciales)

A continuación del header se escriben `NUM_BBs` entradas consecutivas, cada una formada por una cabecera de bloque básico seguida de sus `NUM_ITEMS` elementos (`RaveInstruction` o `AbstractUop`). Asímismo, los bloques básicos puramente escalares, aparecerán como si tuvieran 0 instrucciones.

### 2.1. Cabecera de Basic Block

| **Campo**     | **Tipo**   | **Tamaño** | **Descripción**                                                                                    |
| ------------- | ---------- | ---------- | -------------------------------------------------------------------------------------------------- |
| `BB_ID`       | `uint32_t` | 4 bytes    | Identificador único del bloque básico (`DecodedBasicBlock::id`).                                   |
| `PC_START`    | `uint64_t` | 8 bytes    | Dirección de inicio del bloque básico (`DecodedBasicBlock::pc_start`).                             |
| `HAS_VECTOR`  | `uint8_t`  | 1 byte     | `1` si contiene instrucciones vectoriales (`MixedBlock`), `0` si solo escalares (`ScalarBlock`). |
| `NUM_ITEMS`   | `uint32_t` | 4 bytes    | Número de instrucciones que tiene el BB.                                |

### 2.2. Elementos del Basic Block (`NUM_ITEMS` veces)

Cada elemento comienza con un byte discriminador `IS_UOP`:

- **Si `IS_UOP == 1` (`AbstractUop`):**

  | **Campo** | **Tipo**              | **Tamaño**            | **Descripción**                             |
  | --------- | --------------------- | --------------------- | ------------------------------------------- |
  | `IS_UOP`  | `uint8_t`             | 1 byte                | Valor `1`.                                  |
  | `UOP`     | `travex::AbstractUop` | `sizeof(AbstractUop)` | Struct volcada directamente en binario. |


- **Si `IS_UOP == 0` (`RaveInstruction` — escalar o vectorial no soportada):**
  - Como se ha comentado al inicio de este documento, por el momento las instrucciones escalares no se tratarán, es decir, no se expulsará el resultado. A pesar de ello, si serán tratadas en el traductor para si queremos insertarlas en el hito 2 tener flexibilidad sobre como hacerlo.