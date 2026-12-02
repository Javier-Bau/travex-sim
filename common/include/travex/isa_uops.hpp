#pragma once
#include <cstdint>

namespace travex {

    // Operaciones abstractas (salida de translator, entrada de DynamicScheduler)
    enum class AbstractOp : uint8_t {
        INVALID = 0,
        MEM_TO_VWR,      // L2 -> VWR
        VWR_TO_MEM,      // VWR -> L2
        VRF_TO_VWR,      // VRF -> VWR
        VWR_TO_VRF,      // VWR -> VRF
        VFU_EXEC,        // Operación VFU
        MASK_OP,         // Operación de la unidad de máscaras
        SLIDE,           // Movimiento en Tile Shuffler (o en VFU para SEW < 64)
        VSETVL           // VSETVL
    };

    // Operaciones físicas (salida de DynamicScheduler, entrada de TimingSimulator)
    enum class ConcreteOp : uint8_t {
        INVALID = 0,
        MEM_TO_VWR,      // L2 -> VWR
        VWR_TO_MEM,      // VWR -> L2
        VRF_TO_VWR,      // VRF -> VWR
        VWR_TO_VRF,      // VWR -> VRF
        VWR_TO_VWR,      // VWR -> VWR
        VWR_TO_REG,      // VWR -> REG
        REG_TO_VWR,      // REG -> VWR
        VFU_EXEC,        // Operación VFU
        MASK_OP,         // Operación de la unidad de máscaras
        VSETVL           // VSETVL
        // Slide would not be a concrete op, as it is implemented in the VFU or in the Shuffler, depending on the dynamic context.
    };

    // Modos del Shuffler
    enum class ShufflerMode : uint8_t {
        INVALID = 0,
        SLIDE_UP,
        SLIDE_DOWN,
        BROADCAST
    };

    // Operación interna de la VFU
    enum class AluOp : uint8_t {
        INVALID = 0,
        OP_ADD, OP_SUB, OP_MIN, OP_MAX, OP_AND, OP_OR, OP_XOR,
        OP_MUL, OP_MACC,
        OP_REM, OP_DIV
    };

    // Tipo de acceso a memoria
    enum class MemAccessType : uint8_t {
        INVALID = 0,
        UNIT_STRIDE,
        STRIDED,
        INDEXED
    };

    struct AbstractUop {
        AbstractOp op = AbstractOp::INVALID;
        // As it affects mem, vfu & slide.
        bool is_masked = false;
        
        union {
            struct { int8_t vreg = -1; MemAccessType access_type = MemAccessType::INVALID; } mem;
            struct { int8_t vreg; } vrf_vwr;
            struct { AluOp alu_op; int8_t vd, vs1, vs2; } vfu;
            struct { ShufflerMode mode; int8_t vd, vs; int32_t offset; } slide;
            // VSETVL does not have atributes.
            // We ain't modeling mask ops for the moment.
        };
    };

    
    struct ConcreteUop {
        // TODO
    };

} // namespace travex