#pragma once
#include <cstdint>

namespace travex {

    // Abstract operations (translator output, DynamicScheduler input)
    enum class AbstractOp : uint8_t {
        INVALID = 0,
        LOAD,            // L2 -> VWR
        STORE,           // VWR -> L2 (may imply VRF -> VWR)
        EXEC,            // VFU operation
        MASK_OP,         // Mask unit operation
        SLIDE,           // Tile Shuffler movement (or in VFU for SEW < 64)
        VSETVL           // VSETVL
    };

    // Concrete physical operations (DynamicScheduler output, TimingSimulator input)
    enum class ConcreteOp : uint8_t {
        INVALID = 0,
        MEM_TO_VWR,      // L2 -> VWR
        VWR_TO_MEM,      // VWR -> L2
        VRF_TO_VWR,      // VRF -> VWR
        VWR_TO_VRF,      // VWR -> VRF
        VWR_TO_VWR,      // VWR -> VWR
        VWR_TO_REG,      // VWR -> REG
        REG_TO_VWR,      // REG -> VWR
        VFU_EXEC,        // VFU operation
        MASK_OP,         // Mask unit operation
        VSETVL           // VSETVL
        // Slide would not be a concrete op, as it is implemented in the VFU or in the Shuffler, depending on the dynamic context.
    };

    // Shuffler modes
    enum class ShufflerMode : uint8_t {
        INVALID = 0,
        SLIDE_UP,
        SLIDE_DOWN,
        BROADCAST
    };

    // Internal VFU operation
    enum class AluOp : uint8_t {
        INVALID = 0,
        OP_ADD, OP_SUB, OP_MIN, OP_MAX, OP_AND, OP_OR, OP_XOR,
        OP_MUL, OP_MACC,
        OP_REM, OP_DIV
    };

    // Memory access type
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
            // We do not add vs3 as it would be known by the dynamic scheduler that fused ops use vd as vsrc too.
            struct { AluOp alu_op; int8_t vd, vs1, vs2; } vfu; 
            struct { ShufflerMode mode; int8_t vd, vs; int32_t offset; } slide;
            // VSETVL does not have atributes.
            // We ain't modeling mask ops for the moment.
        };
    };

    
    struct ConcreteUop {
        // TODO
    };

    enum class DynRegType : uint8_t {
        INVALID = 0,
        REC_HEADER,
        REC_BB_EXEC,
        REC_VTYPE,
        REC_SCALAR,
        REC_MASK,
        REC_EOF = 255
    };

    struct DynReg {
        DynRegType type = DynRegType::INVALID;
        union {
            struct {
                uint32_t magic;
                uint8_t  version;
                uint16_t vlen_bits;
                uint8_t  elen_bits;
                uint8_t  cpu_id;
                uint16_t init_vtype;
                uint32_t session_id;
            } header;
            struct { uint32_t bb_id; } bb_exec;
            /** vl_b is the vector length in bytes when vl != VLMAX (0x7FFF in that case).
             *  vtype is the encoded 9-bit vtype value. */
            struct { uint16_t vl_b; uint16_t vtype; } vtype;
            struct { uint32_t insn_idx; uint64_t value; } scalar;
            struct { uint32_t density; } mask;
            struct { uint64_t total_bb_execs; } eof;
        };
    };

} // namespace travex