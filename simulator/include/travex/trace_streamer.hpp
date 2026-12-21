#pragma once
#include "travex/isa_uops.hpp"
#include "travex/bb_types.hpp"
#include <vector>
#include <fstream>
#include <string>

namespace travex::simulator {

    class TraceStreamer {
    private:
        std::ifstream dyn_file;
        std::ifstream bb_file;
    public:
        /** 
         * The constructor must be in charge of verifying the existence of the 
         * trace file, opening it and reading the header. Thus it must verify that
         * the header is all right and that the session_id matches.
         */
        TraceStreamer(const std::string &dyn_file, const std::string &bb_file);

        /**
         * It'll return the next basic block and its corresponding dynamic records. If the EOF
         * is reached, it'll return false.
         */
        bool next_block(DecodedBasicBlock &bb, DynRegs &dyn_regs);
    };
}