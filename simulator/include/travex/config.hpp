#pragma once
#include <string>
#include <cstdint>

namespace travex::simulator {

    struct SimConfig {
        // Variables microarquitectónicas
        uint8_t num_vwrs = 3; 
        uint8_t shuffler_granularity = 2; // 64 bits. 1-> 8 bits, 2-> 16 bits, 3-> 32 bits, 4-> 64 bits
        uint32_t vlen = 16384;
        uint8_t elen = 64;

        // Variables de modos de simulación
        std::string scheduler = "Simple";
        std::string eviction_policy = "FIFO"; 

        // TimingSimulator parameters
        uint32_t issue_width      = 1;
        bool     vau_formatter    = true; // True if VAU and formatter can overlap in pipeline
        uint32_t l2_dead_time     = 1;
        uint32_t l2_rp            = 1;
        uint32_t l2_wp            = 1;
        uint32_t vrf_dead_time    = 1;
        uint32_t vrf_rp           = 1;
        uint32_t vrf_wp           = 1;

        // Latencias base para Hito 1
        uint32_t load            = 20;
        uint32_t store           = 20;
        uint32_t sram_R          = 1;
        uint32_t sram_W          = 1;
        uint32_t shuffler        = 1; // Incluye latencia de shuffler y movimiento hasta VWR
        uint32_t VWR_TO_SHUFFLER = 1; // Latencia de movimiento desde VWR hasta shuffler 
        uint32_t VWR_TO_VRF      = 1; // Latencia de movimiento desde VWR hasta VRF (bypass en shuffler así que no hay latencia extra) 
        uint32_t VWR_TO_REG      = 1;
        uint32_t REG_TO_VWR      = 1; // Latencia de movimiento desde REG hasta VWR (sin tener en cuenta la latencia de VAU o formatter que se bypassean)
        uint32_t REG_TO_REG      = 1;
        uint32_t VFU_arith       = 1;
        uint32_t VFU_formatter   = 1; // Extra cycle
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
