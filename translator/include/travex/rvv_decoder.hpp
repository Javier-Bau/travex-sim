#pragma once
#include <cstdint>
#include <string>
#include <variant>
#include <vector>
#include <unordered_map>
#include "travex/isa_uops.hpp"
#include "travex/json_io.hpp"

namespace travex::translator {

    /* Temporalmente no usado
    enum class RaveInsnKind : uint8_t {
        INVALID = 0,
        SCALAR = 1,
        VECTOR_UNIMPLEMENTED = 2
    }; // Para el kind a partir de este momento estas serán las distinciones.
    */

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
        STORE
    };

    struct OpMetadata {
        InstFamily family;
        std::variant<AluOp, ShufflerMode, MemAccessType> op;
        uint32_t param = 0; // EEW para loads/stores, offset para slides, etc.
    };

    static const std::unordered_map<std::string_view, OpMetadata> RVV_OP_TABLE = {
        {"vadd",       {InstFamily::ARITH,  AluOp::OP_ADD,              0}},
        {"vsub",       {InstFamily::ARITH,  AluOp::OP_SUB,              0}},
        {"vmin",       {InstFamily::ARITH,  AluOp::OP_MIN,              0}},
        {"vle8",       {InstFamily::LOAD,   MemAccessType::UNIT_STRIDE, 8}},
        {"vle16",      {InstFamily::LOAD,   MemAccessType::UNIT_STRIDE, 16}},
        {"vle32",      {InstFamily::LOAD,   MemAccessType::UNIT_STRIDE, 32}},
        {"vle64",      {InstFamily::LOAD,   MemAccessType::UNIT_STRIDE, 64}},
        {"vse8",       {InstFamily::STORE,  MemAccessType::UNIT_STRIDE, 8}},
        {"vse16",      {InstFamily::STORE,  MemAccessType::UNIT_STRIDE, 16}},
        {"vse32",      {InstFamily::STORE,  MemAccessType::UNIT_STRIDE, 32}},
        {"vse64",      {InstFamily::STORE,  MemAccessType::UNIT_STRIDE, 64}},
        {"vslide1up",  {InstFamily::SLIDE,  ShufflerMode::SLIDE_UP,     1}},
        {"vslide1down",{InstFamily::SLIDE,  ShufflerMode::SLIDE_DOWN,   1}}
        // To be completed...
    };

    DecodedBasicBlock decode_basic_block(BasicBlock& bb);
    std::variant<RaveInstruction, std::vector<AbstractUop>> decode_instruction(const RaveInstruction& insn);
} // namespace travex::translator
