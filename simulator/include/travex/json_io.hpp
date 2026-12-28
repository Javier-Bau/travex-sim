#pragma once
#include "travex/config.hpp"
#include "travex/timing_simulator.hpp"
#include <string>

namespace travex::simulator {
    /**
     * It'll dump the simulation stats to a JSON file. Also it'll include the 
     * configuration used for the simulation, so that we could keep track
     * of the parameters used easily.
     */
    void dump_stats(const SimStats& stats, const SimConfig& cfg, const std::string& output_file);

} // namespace travex::simulator
