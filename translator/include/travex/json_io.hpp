#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "travex/rvv_decoder.hpp"
#include "travex/bb_types.hpp"

namespace travex::translator {

    void load_rave_analysis(const std::string& path, RaveAnalysis &analysis);
    int dump_translated_bb(const DecodedBasicBlock& bb, const std::string& output_file);
    int dump_translated_analysis(const std::string& binary,
                                 const std::vector<DecodedBasicBlock>& bbs,
                                 const std::string& output_file);

} // namespace travex::translator
