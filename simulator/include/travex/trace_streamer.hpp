#pragma once
#include "travex/isa_uops.hpp"
#include "travex/bb_types.hpp"
#include <cstdint>
#include <fstream>
#include <string>
#include <unordered_map>

namespace travex::simulator {

    class TraceStreamer {
    private:
        std::ifstream dyn_stream;
        std::unordered_map<uint32_t, DecodedBasicBlock> bbs;
        /** 
         * For the moment we wont use dyn_header. But we'll have to use it to
         * validate vlen, elen and initialize the vtype register in the future. 
         * Sending this information to the DynamicScheduler.
         */
        DynReg dyn_header{};
        uint64_t bb_exec_count = 0;

    public:
        /** 
         * The constructor must be in charge of verifying the existence of the 
         * trace file, opening it and reading the header. Thus it must verify that
         * the header is all right and that the session_id matches.
         */
        TraceStreamer(const std::string& dyn_file, const std::string& bb_file);

        /**
         * Returns the next basic block and its corresponding dynamic records.
         * Returns false when REC_EOF is reached.
         */
        bool next_block(DecodedBasicBlock& bb, DynRegs& dyn_regs);
    };

} // namespace travex::simulator