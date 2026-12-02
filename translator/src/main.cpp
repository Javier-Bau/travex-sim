#include "travex/rvv_decoder.hpp"
#include "travex/uop_mapper.hpp"
#include "travex/json_io.hpp"
#include <stdio.h>

using namespace travex::translator;

int main(int argc, char* argv[]) {

    if(argc != 2) {
        fprintf(stderr, "Usage: %s <input_json_file>\n", argv[0]);
        return 1;
    }

    try {
        
        RaveAnalysis analysis = load_rave_analysis(argv[1]);
        

    } catch (const std::exception& e) {
        std::fprintf(stderr, "[ERROR]%s\n", e.what());
        return 1;
    }

    return 0;
}