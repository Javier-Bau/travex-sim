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
         * Reserves the earliest port in the given vector of ports.
         */
        void reserve_earliest_port(std::vector<uint64_t>& ports, uint64_t busy_until) {
            auto it = ports.begin();
            uint64_t earliest = *it;
            for (auto it = ports.begin(); it != ports.end(); ++it) {
                if (*it < earliest) 
                    earliest = *it;                
            }
           *it = busy_until;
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
        enum class Structure : uint8_t {
            NONE = 0,
            L2_PORT,
            VRF_PORT,
            SHUFFLER,
            VAU,
            FORMATTER
        };
        void record_struct_vs_data_stall(uint64_t earliest_cycle, uint64_t current_cycle, uint64_t port_free, Structure struc, SimStats& stats) {
            if (earliest_cycle <= current_cycle) return; // As it would mean that at the current cycle we can issue the uop.

            uint64_t stall = earliest_cycle - current_cycle; // How many cycles we are going to be stalled.
            if (earliest_cycle == port_free) { // That would mean that the stall is due to the port being busy -> structural stall.
                stats.stall_struct_cycles += stall;
                if (struc == Structure::L2_PORT) {
                    stats.stall_l2_cycles += stall;
                } else if(struc == Structure::VRF_PORT) {
                    stats.stall_vrf_cycles += stall;
                } else if(struc == Structure::SHUFFLER) {
                    stats.stall_shuffler_cycles += stall;
                } else if(struc == Structure::VAU) {
                    stats.stall_vau_cycles += stall;
                } else if(struc == Structure::FORMATTER) {
                    stats.stall_formatter_cycles += stall;
                }
            } else {  // Due to RAW/WAR/WAW hazards.
                stats.stall_data_cycles += stall;
            }
        }

        /** Given a VfuOperand and the current SimState, it will return the corresponding HazardSlot. */
        HazardSlot get_operand_slot(const VfuOperand& op, const SimState& state) {
            switch (op.kind) {
                case VfuOperandKind::VWR:  return state.vwr_busy[static_cast<size_t>(op.idx)];
                case VfuOperandKind::REG:  return state.reg_busy[static_cast<size_t>(op.idx)];
                case VfuOperandKind::NONE: return HazardSlot{};
                default: throw std::runtime_error("[TimingSimulator] Unknown VfuOperandKind");
            }
        }

        /** 
         * Returns the effective busy cycle for the formatter, taking into
         * account whether it can overlap with the VAU or not.
         */
        uint64_t effective_formatter_busy(const SimState& state, const SimConfig& cfg) {
            return cfg.vau_formatter ? state.formatter_busy
                                    : std::max(state.vau_busy, state.formatter_busy);
        }

        /** 
         * Returns the effective busy cycle for the VAU, taking into account
         * whether it can overlap with the formatter or not.
         */
        uint64_t effective_vau_busy(const SimState& state, const SimConfig& cfg) {
            return cfg.vau_formatter ? state.vau_busy 
                                    : std::max(state.vau_busy, state.formatter_busy);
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
                    record_struct_vs_data_stall(earliest_cycle, state.cycle, l2_r_free, Structure::L2_PORT, stats);
                    break;
                }
                case ConcreteOp::VWR_TO_MEM: {
                    uint64_t l2_w_free = earliest_port_cycle(state.L2_w_busy, "[TimingSimulator] No L2 write ports available");

                    /** We calculate the earliest cycle when a VWR will be available to be written. */
                    uint64_t vwr_busy = state.vwr_busy[static_cast<size_t>(uop.mem.vwr_idx)].ready_cycle;

                    earliest_cycle = std::max(l2_w_free, vwr_busy);
                    record_struct_vs_data_stall(earliest_cycle, state.cycle, l2_w_free, Structure::L2_PORT, stats);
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
                    record_struct_vs_data_stall(earliest_cycle, state.cycle, structural_hzrd, Structure::VRF_PORT, stats);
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
                    record_struct_vs_data_stall(earliest_cycle, state.cycle, vrf_w_free, Structure::VRF_PORT, stats);
                    break;

                }
                case ConcreteOp::VWR_TO_VWR:{    
                    const auto& src_vwr = state.vwr_busy[static_cast<size_t>(uop.vwr_to_vwr.src_vwr)];
                    const auto& dst_vwr = state.vwr_busy[static_cast<size_t>(uop.vwr_to_vwr.dst_vwr)];

                    /** 
                     * The vwr needs to be writable when the data is about to be written. Thus, we 
                     * need to take into account the time it takes to move the data from the source VWR 
                     * to the destination VWR (VWR_TO_SHUFFLER & shuffler).
                     */
                    uint64_t src_readable = src_vwr.ready_cycle;
                    /** WAW and WAR hazards */
                    uint64_t dst_free = std::max(dst_vwr.ready_cycle, dst_vwr.last_read_cycle);
                    uint64_t dst_writable = dst_free > cfg.VWR_TO_SHUFFLER+cfg.shuffler ? 
                        (dst_free - (cfg.VWR_TO_SHUFFLER + cfg.shuffler)) : 0;

                    uint64_t vwr_busy = std::max(src_readable, dst_writable);

                    /** 
                     * To reach the Shuffler, we need to take into account the latency 
                     * of moving data from VWR to Shuffler. (VWR_TO_SHUFFLER)
                     */
                    uint64_t shuffler_busy = state.shuffler_busy > cfg.VWR_TO_SHUFFLER ? (state.shuffler_busy - cfg.VWR_TO_SHUFFLER) : 0;

                    earliest_cycle = std::max(vwr_busy, shuffler_busy);
                    
                    record_struct_vs_data_stall(earliest_cycle, state.cycle, shuffler_busy, Structure::SHUFFLER, stats);
                    break;
                }
                case ConcreteOp::VWR_TO_REG:{   
                    const auto& src_vwr = state.vwr_busy[static_cast<size_t>(uop.vwr_to_reg.vwr_idx)];
                    const auto& dst_reg = state.reg_busy[static_cast<size_t>(uop.vwr_to_reg.reg_id)];

                    /** RAW hazard */
                    uint64_t src_readable = src_vwr.ready_cycle;
                    /** WAW and WAR hazards */
                    uint64_t dst_free = std::max(dst_reg.ready_cycle, dst_reg.last_read_cycle);
                    uint64_t dst_writable = dst_free > cfg.VWR_TO_REG ? (dst_free - cfg.VWR_TO_REG) : 0;

                    if(uop.vwr_to_reg.reg_id == 0){
                        earliest_cycle = std::max(src_readable, dst_writable);

                        if (earliest_cycle > state.cycle) {
                            stats.stall_data_cycles += earliest_cycle - state.cycle;
                        }
                    } else {
                        /** 
                         * If the destination register is not R1 then we need to take into account that 
                         * we've got to bypass the VAU (not formatter though).
                         */
                        uint64_t vwr_busy = std::max(src_readable, dst_writable);
                        uint64_t vau_busy = effective_vau_busy(state, cfg);
                        uint64_t vau_bypassable = vau_busy > cfg.VWR_TO_REG ? (vau_busy - cfg.VWR_TO_REG) : 0;

                        earliest_cycle = std::max(vwr_busy, vau_bypassable);
                        record_struct_vs_data_stall(earliest_cycle, state.cycle, vau_bypassable, Structure::VAU, stats);
                    }
                    break;
                }
                case ConcreteOp::REG_TO_VWR: {
                    const auto& src_reg = state.reg_busy[static_cast<size_t>(uop.reg_to_vwr.reg_id)];
                    const auto& dst_vwr = state.vwr_busy[static_cast<size_t>(uop.reg_to_vwr.vwr_idx)];

                    /** RAW hazard */
                    uint64_t src_readable = src_reg.ready_cycle;
                    /** WAW and WAR hazards */
                    uint64_t dst_free = std::max(dst_vwr.ready_cycle, dst_vwr.last_read_cycle);
                    uint64_t dst_writable = dst_free > cfg.REG_TO_VWR ? (dst_free - cfg.REG_TO_VWR) : 0;

                    /** 
                     * For R1 we need to bypass the VAU. In the case of R2, R3 we would
                     * have to bypass the formatter. For R4, we could send it directly
                     * through the Write Source MUX.
                     */
                    if(uop.reg_to_vwr.reg_id == 3){
                        /** R4 */
                        earliest_cycle = std::max(src_readable, dst_writable);

                        if (earliest_cycle > state.cycle) {
                            stats.stall_data_cycles += earliest_cycle - state.cycle;
                        }
                    } else if(uop.reg_to_vwr.reg_id == 1 || uop.reg_to_vwr.reg_id == 2){
                        /** R2, R3 */
                        uint64_t vwr_busy = std::max(src_readable, dst_writable);

                        uint64_t formatter_busy = effective_formatter_busy(state, cfg);
                        earliest_cycle = std::max(vwr_busy, formatter_busy);
                        record_struct_vs_data_stall(earliest_cycle, state.cycle, formatter_busy, Structure::FORMATTER, stats);
                    } else {
                        /** R1 */
                        uint64_t vwr_busy = std::max(src_readable, dst_writable);

                        uint64_t vau_busy = effective_vau_busy(state, cfg);
                        earliest_cycle = std::max(vwr_busy, vau_busy);
                        record_struct_vs_data_stall(earliest_cycle, state.cycle, vau_busy, Structure::VAU, stats);
                    }

                    break;
                }
                case ConcreteOp::REG_TO_REG:{
                    if(uop.reg_to_reg.src_reg == uop.reg_to_reg.dst_reg) 
                        throw std::runtime_error("[TimingSimulator] REG_TO_REG source and destination registers are the same");

                    if(uop.reg_to_reg.dst_reg == 0) 
                        throw std::runtime_error("[TimingSimulator] REG_TO_REG destination is R1, which is not allowed");
                    
                    const auto src_id = static_cast<size_t>(uop.reg_to_reg.src_reg);
                    const auto& src_reg = state.reg_busy[src_id];
                    const auto& dst_reg = state.reg_busy[static_cast<size_t>(uop.reg_to_reg.dst_reg)];

                    /** RAW hazard */
                    uint64_t src_readable = src_reg.ready_cycle;
                    /** WAW and WAR hazards */
                    uint64_t dst_free = std::max(dst_reg.ready_cycle, dst_reg.last_read_cycle);
                    uint64_t dst_writable = dst_free > cfg.REG_TO_REG ? (dst_free - cfg.REG_TO_REG) : 0;

                    /** 
                     * For R1 and R4 we need to bypass the VAU to reach either R2, R3 or R4. 
                     * In the case of R2, R3 we would have to bypass the formatter to 
                     * reach either R2, R3 or R4. 
                     */
                    if(src_id == 1 || src_id == 2){
                        /** R2, R3 */
                        uint64_t vwr_busy = std::max(src_readable, dst_writable);

                        uint64_t formatter_busy = effective_formatter_busy(state, cfg);
                        earliest_cycle = std::max(vwr_busy, formatter_busy);
                        record_struct_vs_data_stall(earliest_cycle, state.cycle, formatter_busy, Structure::FORMATTER, stats);
                    } else {
                        /** R1, R4 */
                        uint64_t vwr_busy = std::max(src_readable, dst_writable);

                        uint64_t vau_busy = effective_vau_busy(state, cfg);
                        earliest_cycle = std::max(vwr_busy, vau_busy);
                        record_struct_vs_data_stall(earliest_cycle, state.cycle, vau_busy, Structure::VAU, stats);
                    }
                    break;
                }
                case ConcreteOp::VFU_EXEC:{
                    VfuOperand dst = uop.vau.dst;
                    VfuOperand src1 = uop.vau.src1;
                    VfuOperand src2 = uop.vau.src2;
                    VfuOperand src3 = uop.vau.src3;

                    uint64_t vwr_busy = 0;
                    /** RAW hazards */
                    for(const auto& op : {src1, src2, src3}) {
                        HazardSlot slot = get_operand_slot(op, state);
                        vwr_busy = std::max(vwr_busy, slot.ready_cycle);
                    }
                    /** WAW and WAR hazards */
                    HazardSlot dst_slot = get_operand_slot(dst, state);
                    uint64_t dst_free = std::max(dst_slot.ready_cycle, dst_slot.last_read_cycle);
                    uint64_t dst_ready = dst_free > cfg.VFU_arith ? (dst_free - cfg.VFU_arith) : 0;

                    vwr_busy = std::max(vwr_busy, dst_ready);

                    /**
                     * If we are not able to use VAU and the formatter at the same time, we
                     * need to take into account the formatter busy cycles too.
                     */
                    uint64_t vau_busy = effective_vau_busy(state, cfg);
                    earliest_cycle = std::max(vwr_busy, vau_busy);

                    record_struct_vs_data_stall(earliest_cycle, state.cycle, vau_busy, Structure::VAU, stats);
                    break;
                }                
                case ConcreteOp::FORMATTER_EXEC: {
                    VfuOperand dst = uop.formatter.dst;

                    uint64_t vwr_busy = 0;
                    /** RAW hazards */
                    size_t i = 0;
                    for(const bool op : {uop.formatter.R1, uop.formatter.R2, uop.formatter.R3, uop.formatter.R4}) {
                        vwr_busy = op ? std::max(vwr_busy, state.reg_busy[i].ready_cycle) : vwr_busy;
                        i++;
                    }
                    /** WAW and WAR hazards */
                    HazardSlot dst_slot = get_operand_slot(dst, state);
                    uint64_t dst_free = std::max(dst_slot.ready_cycle, dst_slot.last_read_cycle);
                    uint64_t dst_ready = dst_free > cfg.VFU_formatter ? (dst_free - cfg.VFU_formatter) : 0;

                    vwr_busy = std::max(vwr_busy, dst_ready);

                    /**
                     * We need to take into account whether we can overlap the VAU and the 
                     * formatter or not.
                     */
                    uint64_t formatter_busy = effective_formatter_busy(state, cfg);
                    earliest_cycle = std::max(vwr_busy, formatter_busy);

                    record_struct_vs_data_stall(earliest_cycle, state.cycle, formatter_busy, Structure::FORMATTER, stats);
                    break;
                }
                /** 
                 * TODO: Implement the rest of the concrete ops. 
                 * 
                 * For now, we consider VSETVL and MASK_OP as no-ops, and they can
                 * execute immediately without any stall. This is might not be correct
                 * though.
                 */
                case ConcreteOp::MASK_OP:         break;
                case ConcreteOp::VSETVL:          break;
                default:
                    throw std::runtime_error("Unknown concrete op");
            }
            return earliest_cycle;
        }

        void record_shuffler_mode(TileShufflerMode mode, SimStats& stats) {
            switch (mode) {
                case TileShufflerMode::BYPASS:        stats.shuffler_bypass++; break;
                case TileShufflerMode::SHIFT_UP:      stats.shuffler_shift_up++; break;
                case TileShufflerMode::SHIFT_DOWN:    stats.shuffler_shift_down++; break;
                case TileShufflerMode::TILE_FIRST:    stats.shuffler_tile_first++; break;
                case TileShufflerMode::REPEAT_PREFIX: stats.shuffler_repeat_prefix++; break;
                default:
                    throw std::runtime_error("[TimingSimulator] Unknown TileShufflerMode");
            }
        }

        /** Issues a uop in the current cycle. It will update the state and stats accordingly. */
        void issue_uop(const ConcreteUop& uop, SimState& state, SimStats& stats, const SimConfig& cfg) {

            switch (uop.op) {
                case ConcreteOp::MEM_TO_VWR: {
                    uint64_t vwr_idx = static_cast<int64_t>(uop.mem.vwr_idx);
                    state.vwr_busy[vwr_idx].ready_cycle = state.cycle + cfg.load;
                    reserve_earliest_port(state.L2_r_busy, state.cycle + cfg.l2_dead_time);

                    break;
                }
                case ConcreteOp::VWR_TO_MEM: {
                    uint64_t vwr_idx = static_cast<int64_t>(uop.mem.vwr_idx);
                    state.vwr_busy[vwr_idx].last_read_cycle = std::max(state.vwr_busy[vwr_idx].last_read_cycle, state.cycle + 1);
                    reserve_earliest_port(state.L2_w_busy, state.cycle + cfg.l2_dead_time);

                    break;
                }
                case ConcreteOp::VRF_TO_VWR:{
                    uint64_t vwr_idx = static_cast<int64_t>(uop.vrf_to_vwr.vwr_idx);
                    state.vwr_busy[vwr_idx].ready_cycle = state.cycle + cfg.sram_R + cfg.shuffler;
                    state.shuffler_busy = state.cycle + cfg.sram_R + cfg.shuffler;
                    record_shuffler_mode(uop.vrf_to_vwr.mode, stats);

                    stats.vrf_busy_cycles += std::max(cfg.sram_R, cfg.vrf_dead_time);
                    stats.shuffler_busy_cycles += cfg.shuffler;

                    reserve_earliest_port(state.VRF_r_busy, state.cycle + cfg.vrf_dead_time);
                    break;
                }
                case ConcreteOp::VWR_TO_VRF: {
                    uint64_t vwr_idx = static_cast<int64_t>(uop.vwr_to_vrf.vwr_idx);
                    state.vwr_busy[vwr_idx].last_read_cycle = std::max(state.vwr_busy[vwr_idx].last_read_cycle, state.cycle + 1);

                    stats.vrf_busy_cycles += std::max(cfg.sram_W, cfg.vrf_dead_time);

                    reserve_earliest_port(state.VRF_w_busy, state.cycle + cfg.vrf_dead_time + cfg.VWR_TO_VRF);
                    break;
                }
                case ConcreteOp::VWR_TO_VWR:{
                    uint64_t src_vwr_idx = static_cast<int64_t>(uop.vwr_to_vwr.src_vwr);
                    uint64_t dst_vwr_idx = static_cast<int64_t>(uop.vwr_to_vwr.dst_vwr);

                    state.vwr_busy[src_vwr_idx].last_read_cycle = std::max(state.vwr_busy[src_vwr_idx].last_read_cycle, state.cycle + 1);
                    state.vwr_busy[dst_vwr_idx].ready_cycle = state.cycle + cfg.VWR_TO_SHUFFLER + cfg.shuffler;
                    state.shuffler_busy = state.cycle + cfg.VWR_TO_SHUFFLER + cfg.shuffler;
                    record_shuffler_mode(uop.vwr_to_vwr.mode, stats);

                    stats.shuffler_busy_cycles += cfg.shuffler;
                    break;
                }
                case ConcreteOp::VWR_TO_REG: {
                    uint64_t src_vwr_idx = static_cast<int64_t>(uop.vwr_to_reg.vwr_idx);
                    uint64_t dst_reg_idx = static_cast<int64_t>(uop.vwr_to_reg.reg_id);

                    state.vwr_busy[src_vwr_idx].last_read_cycle = std::max(state.vwr_busy[src_vwr_idx].last_read_cycle, state.cycle + 1);
                    state.reg_busy[dst_reg_idx].ready_cycle = state.cycle + cfg.VWR_TO_REG;

                    if (dst_reg_idx != 0) {
                        state.vau_busy = state.cycle + cfg.VWR_TO_REG;
                        //stats.vau_busy_cycles += cfg.VWR_TO_REG; as we are bypassing the VAU, we don't count it as busy cycles.
                    }

                    break;
                }
                case ConcreteOp::REG_TO_VWR: {
                    size_t src_reg_idx = static_cast<size_t>(uop.reg_to_vwr.reg_id);
                    size_t dst_vwr_idx = static_cast<size_t>(uop.reg_to_vwr.vwr_idx);

                    state.reg_busy[src_reg_idx].last_read_cycle = std::max(state.reg_busy[src_reg_idx].last_read_cycle, state.cycle + 1);
                    state.vwr_busy[dst_vwr_idx].ready_cycle = state.cycle + cfg.REG_TO_VWR;

                    /** R4 does not need to bypass anything, so we don't update any busy cycles for it. */
                    if (src_reg_idx == 1 || src_reg_idx == 2) {
                        state.formatter_busy = state.cycle + 1;
                    } else if (src_reg_idx == 0) {
                        state.vau_busy = state.cycle + 1;
                    }

                    break;
                }
                case ConcreteOp::REG_TO_REG: {
                    size_t src_reg_idx = static_cast<size_t>(uop.reg_to_reg.src_reg);
                    size_t dst_reg_idx = static_cast<size_t>(uop.reg_to_reg.dst_reg);

                    state.reg_busy[src_reg_idx].last_read_cycle = std::max(state.reg_busy[src_reg_idx].last_read_cycle, state.cycle + 1);
                    state.reg_busy[dst_reg_idx].ready_cycle = state.cycle + cfg.REG_TO_REG;

                    if (src_reg_idx == 1 || src_reg_idx == 2) {
                        state.formatter_busy = state.cycle + cfg.REG_TO_REG;
                    } else {
                        state.vau_busy = state.cycle + cfg.REG_TO_REG;
                    }

                    break;
                }
                // TODO: Implement the rest of the concrete ops. 
                case ConcreteOp::VFU_EXEC: {
                    VfuOperand dst = uop.vau.dst;
                    VfuOperand src1 = uop.vau.src1;
                    VfuOperand src2 = uop.vau.src2;
                    VfuOperand src3 = uop.vau.src3;

                    for(const auto& op : {src1, src2, src3}) {
                        size_t idx = static_cast<size_t>(op.idx);

                        if(op.kind == VfuOperandKind::VWR) {
                            state.vwr_busy[idx].last_read_cycle = std::max(state.vwr_busy[idx].last_read_cycle, state.cycle + 1);
                        } else if(op.kind == VfuOperandKind::REG) {
                            state.reg_busy[idx].last_read_cycle = std::max(state.reg_busy[idx].last_read_cycle, state.cycle + 1);
                        }
                    }

                    size_t idx = static_cast<size_t>(dst.idx);
                    if(dst.kind == VfuOperandKind::VWR) {
                        state.vwr_busy[idx].ready_cycle = state.cycle + cfg.VFU_arith;
                    } else if(dst.kind == VfuOperandKind::REG) {
                        state.reg_busy[idx].ready_cycle = state.cycle + cfg.VFU_arith;
                    }

                    state.vau_busy = state.cycle + cfg.VFU_arith;
                    stats.vau_busy_cycles += cfg.VFU_arith;

                    break;
                }
                case ConcreteOp::FORMATTER_EXEC: {
                    VfuOperand dst = uop.formatter.dst;
                    bool R1 = uop.formatter.R1, R2 = uop.formatter.R2, 
                        R3 = uop.formatter.R3, R4 = uop.formatter.R4;

                    size_t idx = 0;
                    for(const auto& op : {R1, R2, R3, R4}) { 
                        if(op) state.reg_busy[idx].last_read_cycle = std::max(state.reg_busy[idx].last_read_cycle, state.cycle + 1);
                        idx++;
                    }

                    idx = static_cast<size_t>(dst.idx);
                    if(dst.kind == VfuOperandKind::VWR) {
                        state.vwr_busy[idx].ready_cycle = state.cycle + cfg.VFU_formatter;
                    } else if(dst.kind == VfuOperandKind::REG) {
                        state.reg_busy[idx].ready_cycle = state.cycle + cfg.VFU_formatter;
                    }

                    state.formatter_busy = state.cycle + cfg.VFU_formatter;
                    stats.formatter_busy_cycles += cfg.VFU_formatter;

                    break;

                }
                case ConcreteOp::MASK_OP: break;
                case ConcreteOp::VSETVL: break;
                default:
                    throw std::runtime_error("Unknown concrete op");
            }
        }
    } // namespace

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
         * Finalize pending cycles and update sim_stats. To do that we've got
         * to check the busy cycles of all the structures and update the cycle 
         * accordingly.
         */
        for(const auto& vwr : state.vwr_busy) {
            if(vwr.ready_cycle > state.cycle) 
                state.cycle = vwr.ready_cycle;
            if(vwr.last_read_cycle > state.cycle) 
                state.cycle = vwr.last_read_cycle;
        }
            
        for(const auto& reg : state.reg_busy){ 
            if(reg.ready_cycle > state.cycle) 
                state.cycle = reg.ready_cycle;
            if(reg.last_read_cycle > state.cycle) 
                state.cycle = reg.last_read_cycle;
        }
            
        for(const auto& port : state.L2_r_busy)
            if(port > state.cycle) 
                state.cycle = port;
        
        for(const auto& port : state.L2_w_busy)
            if(port > state.cycle) 
                state.cycle = port;
        
        for(const auto& port : state.VRF_r_busy)
            if(port > state.cycle) 
                state.cycle = port;
        
        for(const auto& port : state.VRF_w_busy)
            if(port > state.cycle) 
                state.cycle = port;
        
        if(state.shuffler_busy > state.cycle) 
            state.cycle = state.shuffler_busy;

        if(state.vau_busy > state.cycle) 
            state.cycle = state.vau_busy;

        if(state.formatter_busy > state.cycle) 
            state.cycle = state.formatter_busy;

        /** Update the total cycles in the simulation statistics. */
        sim_stats.total_cycles = state.cycle;
    }
} // namespace travex::simulator