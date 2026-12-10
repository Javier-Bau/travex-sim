#include "travex/rvv_decoder.hpp"
#include "travex/json_io.hpp"
#include "travex/bb_types.hpp"
#include <stdio.h>

using namespace travex;
using namespace travex::translator;

int main(int argc, char* argv[]) {

    if(argc != 3) {
        fprintf(stderr, "Usage: %s <input_json_file> <output_json_file>\n", argv[0]);
        return 1;
    }

    try {
        RaveAnalysis analysis = load_rave_analysis(argv[1]);
        std::vector<DecodedBasicBlock> decoded_bbs;
        decoded_bbs.reserve(analysis.nodes.size());

        for (auto& bb : analysis.nodes) {
            decoded_bbs.push_back(decode_basic_block(bb));
        }

        if (dump_translated_analysis(analysis.binary, decoded_bbs, argv[2]) < 0) {
            fprintf(stderr, "Failed to dump translated analysis to %s\n", argv[2]);
            return 1;
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "[ERROR]%s\n", e.what());
        return 1;
    }

    return 0;
}