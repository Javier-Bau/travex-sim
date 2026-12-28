#pragma once
#include <vector>
#include <cstdint>
#include <string>
#include <variant>
#include "travex/isa_uops.hpp"

namespace travex {
    /** Specification of bin versions. */
    inline constexpr uint32_t BBTB_MAGIC   = 0x42544242; // "BBTB" in little-endian
    inline constexpr uint32_t BBTB_VERSION = 1;

    inline constexpr uint32_t DYN_MAGIC    = 0x59444552; // "REDY" in little-endian
    inline constexpr uint8_t  DYN_VERSION  = 1;

    struct RaveInstruction {
        std::string disasm;
        int kind = 0;
        int16_t dst_reg = -1;  // -1 if empty
        std::vector<uint8_t> src_regs;
    };

    struct BasicBlock {
        uint32_t id = 0;
        uint64_t pc_start = 0;
        bool has_vector = false; // To check whether it has vector instructions or not
        std::vector<RaveInstruction> instructions;
    };

    struct RaveAnalysis {
        std::string binary;
        uint32_t session_id = 0;
        uint32_t total_unique_bbs = 0;
        std::vector<BasicBlock> nodes;
    };

    // Copying scalar blocks in O(1)
    using ScalarBlock = std::vector<RaveInstruction>;
    using MixedBlock  = std::vector<std::variant<RaveInstruction, AbstractUop>>;
    struct DecodedBasicBlock {
        uint32_t id = 0;
        uint64_t pc_start = 0;
        bool has_vector = false; // To check whether it has vector instructions or not
        std::variant<ScalarBlock, MixedBlock> instructions;
    };

    enum class InstFamily : uint8_t {
        INVALID = 0,
        ARITH,
        SLIDE,
        LOAD,
        STORE,
        VSETVL
    };

    struct OpMetadata {
        InstFamily family;
        std::variant<std::monostate, AluOp, ShufflerMode, MemAccessType> op;
        uint32_t param = 0; // EEW for loads/stores, offset for slides, etc.
    };
} // namespace travex