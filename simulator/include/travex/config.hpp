#pragma once
#include <string>
#include <cstdint>

namespace travex::simulator {

    struct SimConfig {
        // Variables microarquitectónicas
        uint8_t num_vwrs = 3; 
        uint8_t shuffler_granularity = 3; // 64 bits. 1-> 8 bits, 2-> 16 bits, 3-> 32 bits, 4-> 64 bits
        uint32_t vlen = 16384;
        uint8_t elen = 64;

        // Variables de modos de simulación
        std::string scheduler = "Simple";
        std::string eviction_policy = "FIFO"; 

        // Latencias base para Hito 1
        uint32_t load          = 20;
        uint32_t store         = 20;
        uint32_t sram_R        = 1;
        uint32_t sram_W        = 1;
        uint32_t VWR_TO_VWR    = 1; // Incluye paso por el VWR
        uint32_t VWR_TO_REG    = 1;
        uint32_t VFU_arith     = 1;
        uint32_t VFU_formatter = 1; // Extra cycle
        /** 
         * Faltaría modelar instrucciones de máscara, movimientos quizás a registros
         * que no sean el primero (que tengan que pasar por arith), operaciones más
         * complejas en VFU, como quizás multiplicación, división, fp...
         * 
         * También, para cuando haya instrucciones escalares, es importante modelar el timing
         * de eso junto con los diferentes modos.
         * 
         * Por último, será importante poder incorporar dead time etc en memoria, y por ejemplo
         * pera los stores, permitir segmentación.
         */
    };

    SimConfig load_cfg(const std::string& path);

} // namespace travex::simulator
