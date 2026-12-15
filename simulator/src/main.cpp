#include "json11/json11.hpp"
#include "travex/bb_types.hpp"
#include "travex/dynamic_scheduler.hpp"
#include "travex/config.hpp"
#include <stdio.h>

using namespace travex;
using namespace travex::simulator;

int main(int argc, char* argv[]) {

    if(argc != 3) {
        fprintf(stderr, "Usage: %s <translated_json_file> <input_bin_file>\n", argv[0]);
        return 1;
    }

    return 0;
}