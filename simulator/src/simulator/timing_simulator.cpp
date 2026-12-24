#include "travex/timing_simulator.hpp"
#include "travex/debug.hpp"

namespace travex::simulator {
    namespace {
        /** Updates the number of execution of a concrete operation. */
        void update_concrete_op(ConcreteOp op, SimStats& stats) {
            switch (op) {
                case ConcreteOp::MEM_TO_VWR:      stats.mem_to_vwr++; break;
                case ConcreteOp::VWR_TO_MEM:      stats.vwr_to_mem++; break;
                case ConcreteOp::VRF_TO_VWR:      stats.vrf_to_vwr++; break;
                case ConcreteOp::VWR_TO_VRF:      stats.vwr_to_vrf++; break;
                case ConcreteOp::VWR_TO_VWR:      stats.vwr_to_vwr++; break;
                case ConcreteOp::VWR_TO_REG:      stats.vwr_to_reg++; break;
                case ConcreteOp::REG_TO_VWR:      stats.reg_to_vwr++; break;
                case ConcreteOp::REG_TO_REG:      stats.reg_to_reg++; break;
                case ConcreteOp::VFU_EXEC:        stats.vfu_exec++; break;
                case ConcreteOp::FORMATTER_EXEC:  stats.formatter_exec++; break;
                case ConcreteOp::MASK_OP:         stats.mask_op++; break;
                case ConcreteOp::VSETVL:          stats.vsetvl++; break;
                default:
                    throw std::runtime_error("Unknown concrete op");
            }
            stats.total_uops++;
        }

        /**
         * If it is not possible to issue the uop in the current cycle it will update
         * stats stall counters and return the earliest cycle when it can be issued.
         * 
         * Otherwise, it will return the current cycle.
         */
        uint64_t earliest_ready_cycle(const ConcreteUop& uop, const SimState& state, SimStats& stats) {
            // TODO
            (void) uop; (void) state; (void) stats; // Para que no salte el warning
            return 0;
        }

        /** Issues a uop in the current cycle. It will update the state and stats accordingly. */
        void issue_uop(const ConcreteUop& uop, SimState& state, SimStats& stats, const SimConfig& cfg) {
            // TODO
            (void) uop; (void) state; (void) stats; (void) cfg; // Para que no salte el warning
        }
    }

    void TimingSimulator::simulate(const std::vector<ConcreteUop>& uops) {
        for (const auto& uop : uops) {
            if (state.issued_uops >= cfg.issue_width) {
                state.cycle++;
                state.issued_uops = 0;
            }

            update_concrete_op(uop.op, sim_stats);   

            uint64_t earliest_cycle = earliest_ready_cycle(uop, state, sim_stats);    
            if(earliest_cycle > state.cycle) {
                state.cycle = earliest_cycle;
                state.issued_uops = 0;
            }

            issue_uop(uop, state, sim_stats, cfg);
            state.issued_uops++;
        }
    }

    void TimingSimulator::finalize() {
        /** 
         * TODO: Finalize pending uops and update sim_stats. It might not be  
         * necessary though as issue_uop should be the one to update the cycle and stats.
         */
    }
}