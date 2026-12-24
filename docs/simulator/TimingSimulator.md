Diseño y responsabilidades del TimingSimulator en `simulator/`.
## 1. Responsabilidad
* No adelantar instrucciones, es decir, las microinstrucciones que llegan deberán emitirse en orden. Si se produce alguna dependencia de datos etc se deberá de hacer un yield sin permitir emisión fuera de orden en esta etapa. Se entiende que el `DynamicScheduler` ya ha realizado ese trabajo.
* Contabilizar el número de ciclos, llevando control de cuando se libera cada estructura (y conociendo el número de ciclos que tarda cada operación) y de que microinstrucciones hacen uso de cada una de ellas.
* Contabilizar el número de evictions, de movimientos de shuffler de cada tipo, de operaciones en el formatter... Es decir, recopilación de estadísticas de movimiento a lo largo del layout en general.
* Detección y captura de dependencias a nivel de VWRs y registros internos (R1..R4).
* Desglose de ciclos, es decir, interpretar no únicamente cuantas veces se han hecho que cosas si no cuantos ciclos ha estado x recurso ocupado...
## 2. Arquitectura y configuración

A diferencia de `DynamicScheduler` o `EvictionPolicy`, `TimingSimulator` no contará con una clase abstracta, ya que su comportamiento es muy determinista. Lo único que cambia entre una simulación u otra, si eso, es la configuración (latencias, recursos...), el trabajo de decisión y ordenación se encargarán los otros modulos.

Podemos ver el `TimingSimulator` como una **cola in-order con ancho máximo**, en la que tenemos un número máximo de emisiones por ciclo (equivalentes a cuantas instrucciones podríamos manejar por parte del controlador en un único ciclo), pero garantizando siempre esa emisión en orden. Si alguna microinstrucción de dentro de la ventana actual no se emite no se emiten más por mucho que no hayamos alcanzado el límite de emisiones en ese ciclo.

También es importante que se tenga en cuenta para la detección de hazards un control del estado actual, para eso usaremos varias estructuras:
* **vau y formatter**: Ciclo en el que se liberan las vau's/formatter's. Es importante tener en cuenta que todas las vfu tienen que estar operando sobre la misma uop por el momento, no se permite que la mitad superior trabaje sobre algo y la mitad inferior sobre otra cosa.
* Luego contaremos con estructuras que se definen igual que las anteriormente mencionadas como: **shuffler**, que indica cuando está disponible el shuffler.
* **VWRs y REG**: Guardará un par de valores para cada vwr / reg. El primer valor representará cuando estará disponible un valor en este VWR. El segundo valor, representará cuando un valor ya ha sido leido por las uops dependientes, para no hacer una eviction temprana.
* **VRF:** Contará con un uint para cada puerto en el que se indique cuando podrá ejecutarse una nueva solicitud ahí, limitando obviamente los movimientos VRF <-> VWR.
* **L2:** Contará con un uint para cada puerto de lectura y escritura en el que se indique cuando podrá ejecutarse una nueva solicitud ahí (respetando su `dead_time`).

## 3. Parametros de optimización en `config.json`

Entre los parametros de configuración encontramos:
* **issue_width:** número máximo de emisiones por ciclo de la cola in-order.
* **vau_formatter**: Indica si vau y formatter pueden solaparse.
* **latency**: indica la latencia para cada uop, quizás convendría especificarlo más en detalle para alguna uop en las que quizas el paso por el shuffler puede implicar más o menos latencia etc, pero de momento lo dejamos muy determinista.
* **L2_dead_time**: Dead time de L2.
* **L2_RP:** Número de puertos de lectura de la L2.
* **L2_WP:** Número de puertos de escritura de la L2.
* **VRF_dead_time**: Dead time de VRF.
* **VRF_RP:** Número de puertos de lectura de VRF.
* **VRF_WP:** Número de puertos de escritura de VRF.