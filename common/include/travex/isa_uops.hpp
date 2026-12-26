#pragma once
#include <cstdint>
#include <vector>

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
        REG_TO_REG,      // REG -> REG (the only moves allowed are: R1 -> RX; R2, R3 -> R4, R2, R3 and R4 -> R2, R3)
        VFU_EXEC,        // VFU operation
        FORMATTER_EXEC,  // FORMATTER operation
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

    // TODO: Shift Up / down?
    // Internal VAU operation
    enum class AluOp : uint8_t {
        INVALID = 0,
        // Add/SUB unit
        OP_ADD, OP_SUB, OP_MIN, OP_MAX,
        // SHIFTER segmented
        OP_SHIFT
    };

    // Internal FORMATTER operation
    enum class FormatterOp : uint8_t {
        INVALID = 0,
        ZIP_PRODUCT,
        EXTEND, NARROW,
        ALIGN_BYTES,
        MERGE_ELEMENT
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
    
    // Concrete Tile Shuffler modes (used in ConcreteUop)
    enum class TileShufflerMode : uint8_t {
        INVALID = 0,
        BYPASS,
        SHIFT_UP,
        SHIFT_DOWN,
        TILE_FIRST,
        REPEAT_PREFIX
    };

    enum class VfuOperandKind : uint8_t {
        NONE = 0,
        VWR,
        REG
    };

    struct VfuOperand {
        VfuOperandKind kind = VfuOperandKind::NONE;
        int8_t idx = -1;
    };

    struct ConcreteUop {
        ConcreteOp op = ConcreteOp::INVALID;
        bool is_masked = false;
        uint16_t mask_density = 0; // Popcount / density from REC_MASK (0..16384)

        union {
            struct { int8_t vreg; int8_t vwr_idx; MemAccessType access_type; } mem; // Store & load.
            struct { int8_t vreg; int8_t vwr_idx; TileShufflerMode mode; uint8_t payload; } vrf_to_vwr;
            struct { int8_t vreg; int8_t vwr_idx; } vwr_to_vrf;
            struct { int8_t vwr_idx; int8_t reg_id; uint8_t offset; } vwr_to_reg;
            struct { int8_t reg_id; int8_t vwr_idx; } reg_to_vwr;
            struct { int8_t src_vwr; int8_t dst_vwr; TileShufflerMode mode; uint8_t payload; } vwr_to_vwr;
            struct { int8_t src_reg; int8_t dst_reg; } reg_to_reg;
            struct { AluOp alu_op; VfuOperand dst, src1, src2, src3; } vau; 
            struct { FormatterOp alu_op; VfuOperand dst; bool R1, R2, R3, R4; } formatter; 
            // VSETVL and MASK_OP have no extra attributes for now.
        };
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
            /**
             * vl_b is the vector length in bytes (15 bits).
             * vtype is the encoded 9-bit vtype value. 
             * 
             * vill: vtype[8] == 1
             */
            struct { uint16_t vl_b; uint16_t vtype; } vtype;
            struct { uint32_t insn_idx; uint64_t value; } scalar;
            struct { uint32_t density; } mask;
        };
    };

    using DynRegs = std::vector<DynReg>;

} // namespace travex