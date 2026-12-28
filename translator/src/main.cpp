#include "travex/rvv_decoder.hpp"
#include "travex/json_io.hpp"
#include "travex/bin_io.hpp"
#include "travex/bb_types.hpp"
#include <cstdio>
#include <getopt.h>
#include <string>
#include <vector>

using namespace travex;
using namespace travex::translator;

namespace {
    void print_usage(const char* prog) {
        std::fprintf(stderr, "Usage: %s -i <input_json_file> -o <output_file> [--dump-json]\n", prog);
    }
} // namespace

int main(int argc, char* argv[]) {
    std::string input_file;
    std::string output_file;
    bool dump_json = false;

    const option long_opts[] = {
        {"dump-json", no_argument, nullptr, 'j'},
        {"help", no_argument, nullptr, 'h'},
        {nullptr, 0, nullptr, 0 }
    };

    /**
     * -j: Dump the translated analysis in JSON format.
     * -o: Specify the output file path.
     * -i: Specify the input JSON file path containing the RaveAnalysis.
     * -h: Display help message.
     */
    int opt;
    while ((opt = getopt_long(argc, argv, "i:o:h:j", long_opts, nullptr)) != -1) {
        switch (opt) {
            case 'i':
                input_file = optarg;
                break;
            case 'o':
                output_file = optarg;
                break;
            case 'j':
                dump_json = true;
                break;
            case 'h':
                print_usage(argv[0]);
                return 0;
            default:
                print_usage(argv[0]);
                return 1;
        }
    }

    if (input_file.empty() || output_file.empty()) {
        print_usage(argv[0]);
        return 1;
    }

    try {
        RaveAnalysis analysis;
        load_rave_analysis(input_file, analysis);
        std::vector<DecodedBasicBlock> decoded_bbs;
        decoded_bbs.reserve(analysis.nodes.size());

        for (auto& bb : analysis.nodes) {
            decoded_bbs.push_back(decode_basic_block(bb));
        }

        /** 
         * Json output would be more human-readable and easier to analyze, however, will not be the  
         * accepted format by the simulator. 
         * 
         * The simulator expects a binary format.
         */
        if (dump_json) {
            if (dump_translated_analysis(analysis.binary, decoded_bbs, output_file) < 0) {
                std::fprintf(stderr, "Failed to dump translated analysis to %s\n", output_file.c_str());
                return 1;
            }
        } else {
            if (dump_translated_bin(analysis.binary, decoded_bbs, output_file, analysis.session_id) < 0) {
                std::fprintf(stderr, "Failed to dump translated binary to %s\n", output_file.c_str());
                return 1;
            }
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "[ERROR] %s\n", e.what());
        return 1;
    }

    return 0;
}