#include "json11/json11.hpp"
#include "travex/bb_types.hpp"
#include "travex/timing_simulator.hpp"
#include "travex/dynamic_scheduler.hpp"
#include "travex/trace_streamer.hpp"
#include "travex/config.hpp"
#include "travex/debug.hpp"
#include <stdio.h>
#include <getopt.h>

using namespace travex;
using namespace travex::simulator;

namespace {
    void print_usage(const char* prog) {
        std::fprintf(stderr,
                     "Usage: %s -d <input_bin_file> -b <translated_bin_file> [-c <config_file>] [--debug]\n",
                     prog);
    }
} // namespace

int main(int argc, char* argv[]) {
    std::string config_file;
    std::string dyn_file;
    std::string bb_file;
    int debug_enabled = false;

    const option long_opts[] = {
        {"debug", no_argument, &debug_enabled, 1},
        {"help",  no_argument, nullptr, 'h'},
        {nullptr, 0, nullptr, 0}
    };

    int opt;
    while ((opt = getopt_long(argc, argv, "d:b:c:h", long_opts, nullptr)) != -1) {
        switch (opt) { 
            case 0: 
                break;
            case 'd':
                dyn_file = optarg;
                break;
            case 'b':
                bb_file = optarg;
                break;
            case 'c':
                config_file = optarg;
                break;
            case 'h':
                print_usage(argv[0]);
                return 0;
            default:
                print_usage(argv[0]);
                return 1;
        }
    }

    if (dyn_file.empty() || bb_file.empty()) {
        print_usage(argv[0]);
        return 1;
    }
    
    if (debug_enabled) {
        debug::set_enabled(true);
        debug::log("INFO", "Debug mode enabled.\n");
    }

    try {
        // Use default SimConfig until config.json loader is implemented
        SimConfig cfg{};
        if (!config_file.empty()) 
            std::fprintf(stderr, "[WARN] Config file ignored (using default SimConfig).\n");

        TraceStreamer streamer(dyn_file, bb_file);
        auto scheduler = create_scheduler(cfg);
        TimingSimulator timing_simulator(cfg);

        DecodedBasicBlock bb;
        DynRegs dyn_regs;

        while (streamer.next_block(bb, dyn_regs)) {
            auto concrete_uops = scheduler->schedule(bb, dyn_regs);
            if (debug::is_enabled()) {
                if (concrete_uops.size() > 0) {
                    debug::log("MAIN", "BB id=" + std::to_string(bb.id) +
                                       " concrete_uops=" + std::to_string(concrete_uops.size()));
                    debug::print_concrete_uops(concrete_uops);
                }
            }
            timing_simulator.simulate(concrete_uops);
        }
        // To make sure all pending operations are completed.
        timing_simulator.finalize();
        SimStats stats = timing_simulator.stats();
        (void) stats; // Para que no salte el warning
        // TODO: print stats

    } catch (const std::exception& e) {
        std::fprintf(stderr, "[ERROR] %s\n", e.what());
        return 1;
    }

    return 0;
}