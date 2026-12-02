#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace travex::translator {

    struct RaveInstruction {
        std::string disasm;
        int kind = 0;
        int16_t dst_reg = -1;  // -1 if empty
        std::vector<uint8_t> src_regs;
    };

    struct BasicBlock {
        uint32_t id = 0;
        uint64_t pc_start = 0;
        uint64_t pc_end = 0;
        uint64_t exec_count = 0;
        bool has_vector = false; // To check whether it has vector instructions or not
        std::vector<RaveInstruction> instructions;
    };

    struct RaveAnalysis {
        std::string binary;
        uint32_t total_unique_bbs = 0;
        std::vector<BasicBlock> nodes;
    };

    RaveAnalysis load_rave_analysis(const std::string& path);

} // namespace travex::translator
