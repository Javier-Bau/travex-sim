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
         * Given a vector of available cycle ports, it returns the earliest cycle when one 
         * of the ports will be available.
         */
        uint64_t earliest_port_cycle(const std::vector<uint64_t>& ports, const char* err_msg) {
            if (ports.empty()) 
                throw std::runtime_error(err_msg);
            
            uint64_t earliest = ports[0];
            for (size_t i = 1; i < ports.size(); ++i) {
                earliest = std::min(earliest, ports[i]);
            }
            return earliest;
        }

        /**
         * Given the earliest cycle when a uop could be issued, the current cycle and the cycle
         * when a port will or was free, it will update the stall counters in stats accordingly.
         */
        void record_struct_vs_data_stall(uint64_t earliest_cycle, uint64_t current_cycle, uint64_t port_free, bool is_l2, SimStats& stats) {
            if (earliest_cycle <= current_cycle) return; // As it would mean that at the current cycle we can issue the uop.

            uint64_t stall = earliest_cycle - current_cycle; // How many cycles we are going to be stalled.
            if (earliest_cycle == port_free) { // That would mean that the stall is due to the port being busy -> structural stall.
                stats.stall_struct_cycles += stall;
                if (is_l2) stats.stall_l2_cycles += stall; // If it is not an L2 port, it is a structural stall but not an L2 stall.
            } else {  // Due to RAW/WAR/WAW hazards.
                stats.stall_data_cycles += stall;
            }
        }

        /**
         * If it is not possible to issue the uop in the current cycle it will update
         * stats stall counters and return the earliest cycle when it can be issued.
         * 
         * Otherwise, it will return a value <= current_cycle.
         */
        uint64_t earliest_ready_cycle(const ConcreteUop& uop, const SimState& state, SimStats& stats, const SimConfig& cfg) {
            uint64_t earliest_cycle = state.cycle;
            switch (uop.op) {
                case ConcreteOp::MEM_TO_VWR: {
                    uint64_t l2_r_free = earliest_port_cycle(state.L2_r_busy, "[TimingSimulator] No L2 read ports available");

                    /** 
                     * We calculate the earliest cycle when a VWR will be available to be written.
                     * Taking into account the load latency.
                     */
                    const auto& dst_vwr = state.vwr_busy[static_cast<size_t>(uop.mem.vwr_idx)];
                    uint64_t vwr_free = std::max(dst_vwr.ready_cycle, dst_vwr.last_read_cycle);
                    uint64_t vwr_busy = (vwr_free > cfg.load) ? (vwr_free - cfg.load) : 0;

                    earliest_cycle = std::max(l2_r_free, vwr_busy);
                    record_struct_vs_data_stall(earliest_cycle, state.cycle, l2_r_free, true, stats);
                    break;
                }
                case ConcreteOp::VWR_TO_MEM: {
                    uint64_t l2_w_free = earliest_port_cycle(state.L2_w_busy, "[TimingSimulator] No L2 write ports available");

                    /** We calculate the earliest cycle when a VWR will be available to be written. */
                    uint64_t vwr_busy = state.vwr_busy[static_cast<size_t>(uop.mem.vwr_idx)].ready_cycle;

                    earliest_cycle = std::max(l2_w_free, vwr_busy);
                    record_struct_vs_data_stall(earliest_cycle, state.cycle, l2_w_free, true, stats);
                    break;
                } 
                case ConcreteOp::VRF_TO_VWR: {
                    uint64_t vrf_r_free = earliest_port_cycle(state.VRF_r_busy, "[TimingSimulator] No VRF read ports available");
                    
                    /** We've got to take into account WAW and WAR hazards. */
                    const auto& dst_vwr = state.vwr_busy[static_cast<size_t>(uop.vrf_to_vwr.vwr_idx)];
                    uint64_t vwr_free = std::max(dst_vwr.ready_cycle, dst_vwr.last_read_cycle);
                    uint64_t vwr_busy = (vwr_free > (cfg.sram_R + cfg.shuffler)) ? (vwr_free - (cfg.sram_R + cfg.shuffler)) : 0;
                    
                    /** 
                     * We've got to take into account the Shuffler too. Thus, we will divide 
                     * into structural hazard (Shuffler or VRF port) and data hazard (VWR).
                     */
                    uint64_t shuffler_busy = state.shuffler_busy > cfg.sram_R ? (state.shuffler_busy - cfg.sram_R) : 0;
                    uint64_t structural_hzrd = std::max(vrf_r_free, shuffler_busy);

                    earliest_cycle = std::max(structural_hzrd, vwr_busy);
                    record_struct_vs_data_stall(earliest_cycle, state.cycle, structural_hzrd, false, stats);
                    break;
                }
                case ConcreteOp::VWR_TO_VRF: {
                    uint64_t vrf_w_port = earliest_port_cycle(state.VRF_w_busy, "[TimingSimulator] No VRF write ports available");
                    uint64_t vrf_w_free = (vrf_w_port > cfg.VWR_TO_VRF) ? (vrf_w_port - cfg.VWR_TO_VRF) : 0;
                    
                    /** 
                     * We've got to take into account RAW hazard. 
                     * 
                     * As whenever the data is ready we would be able to move it (if the VRF allows it),
                     * we do not need to take into account any latency here.
                    */
                    const auto& src_vwr = state.vwr_busy[static_cast<size_t>(uop.vwr_to_vrf.vwr_idx)];
                    uint64_t vwr_busy = src_vwr.ready_cycle; 

                    earliest_cycle = std::max(vrf_w_free, vwr_busy);
                    record_struct_vs_data_stall(earliest_cycle, state.cycle, vrf_w_free, false, stats);
                    break;

                }
                // TODO: Implement the rest of the concrete ops.
                case ConcreteOp::VWR_TO_VWR:      break;
                case ConcreteOp::VWR_TO_REG:      break;
                case ConcreteOp::REG_TO_VWR:      break;
                case ConcreteOp::REG_TO_REG:      break;
                case ConcreteOp::VFU_EXEC:        break;
                case ConcreteOp::FORMATTER_EXEC:  break;
                case ConcreteOp::MASK_OP:         break;
                case ConcreteOp::VSETVL:          break;
                default:
                    throw std::runtime_error("Unknown concrete op");
            }
            return earliest_cycle;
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

            uint64_t earliest_cycle = earliest_ready_cycle(uop, state, sim_stats, cfg);    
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