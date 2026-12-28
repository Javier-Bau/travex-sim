#pragma once
#include "travex/debug.hpp"
#include "travex/config.hpp"
#include "travex/isa_uops.hpp"
#include <array>
#include <cstdint>
#include <vector>
#include <stdexcept>

namespace travex::simulator {

    struct HazardSlot {
        uint64_t ready_cycle = 0;     // Cycle when written data becomes available.
        uint64_t last_read_cycle = 0; // Last cycle when current data is still being read.
    };
    
    struct SimState {
        uint64_t cycle = 0;
        uint32_t issued_uops = 0;
        uint64_t vau_busy = 0;
        uint64_t formatter_busy = 0;
        /**
         * Tracks only the release cycle for the moment (not [start, end) intervals) 
         * to enforce strict in-order usage of the shuffler without out-of-order slot stealing.
         * 
         * We'll think about maybe allowing overlaping usage of the shuffler in the future.
        */ 
        uint64_t shuffler_busy = 0;
        std::vector<HazardSlot> vwr_busy;
        std::array<HazardSlot, 4> reg_busy{}; // R1..R4
        std::vector<uint64_t> VRF_r_busy;
        std::vector<uint64_t> VRF_w_busy;
        std::vector<uint64_t> L2_r_busy;
        std::vector<uint64_t> L2_w_busy;
    };

    struct SimStats {
        uint64_t total_cycles = 0;
        uint64_t total_uops = 0;

        /** ConcreteOp counts */
        uint64_t mem_to_vwr = 0;
        uint64_t vwr_to_mem = 0;
        uint64_t vrf_to_vwr = 0;
        uint64_t vwr_to_vrf = 0; // Evictions
        uint64_t vwr_to_vwr = 0;
        uint64_t vwr_to_reg = 0;
        uint64_t reg_to_vwr = 0;
        uint64_t reg_to_reg = 0;
        uint64_t vfu_exec = 0;
        uint64_t formatter_exec = 0;
        uint64_t mask_op = 0;
        uint64_t vsetvl = 0;

        /** Tile Shuffler breakdown by mode */
        uint64_t shuffler_bypass = 0;
        uint64_t shuffler_shift_up = 0;
        uint64_t shuffler_shift_down = 0;
        uint64_t shuffler_tile_first = 0;
        uint64_t shuffler_repeat_prefix = 0;

        /** Resource busy / stall cycles */
        uint64_t vau_busy_cycles = 0;
        uint64_t formatter_busy_cycles = 0;
        uint64_t shuffler_busy_cycles = 0;
        uint64_t vrf_busy_cycles = 0;
        
        uint64_t stall_data_cycles = 0;
        uint64_t stall_struct_cycles = 0;
        uint64_t stall_vrf_cycles = 0; 
        uint64_t stall_formatter_cycles = 0; 
        uint64_t stall_vau_cycles = 0; 
        uint64_t stall_shuffler_cycles = 0;
        uint64_t stall_l2_cycles = 0; // How many cycles an instruction was stalled waiting for a L2 port to get free.
    };

    class TimingSimulator {
        SimConfig cfg;
        SimState state;
        SimStats sim_stats;
    public:
        explicit TimingSimulator(const SimConfig& config) : cfg(config) {
            if(cfg.vrf_dead_time < cfg.sram_R || cfg.vrf_dead_time < cfg.sram_W) 
                throw std::runtime_error("[TimingSimulator] VRF dead time must be >= SRAM latencies");
            state.vwr_busy.assign(cfg.num_vwrs, HazardSlot{});
            state.VRF_r_busy.assign(cfg.vrf_rp, 0);
            state.VRF_w_busy.assign(cfg.vrf_wp, 0);
            state.L2_r_busy.assign(cfg.l2_rp, 0);
            state.L2_w_busy.assign(cfg.l2_wp, 0);            
        }
        ~TimingSimulator() = default;

        void simulate(const std::vector<ConcreteUop>& uops);
        void finalize();
        const SimStats& stats() const { return sim_stats; }
    };
} // namespace travex::simulator