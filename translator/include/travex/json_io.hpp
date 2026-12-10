#pragma once
#include <cstdint>
#include <string>
#include "travex/rvv_decoder.hpp"
#include "travex/bb_types.hpp"

namespace travex::translator {

    RaveAnalysis load_rave_analysis(const std::string& path);
    int dump_translated_bb(const DecodedBasicBlock& bb, const std::string& output_file);

} // namespace travex::translator
