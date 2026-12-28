/**
 * TODO: mask_op.
 * TODO: take into account reg as vreg may be onto a reg instead of a vwr
 * TODO: Maybe keep each scheduler in an only file.
 * TODO: 3 vs on emit_exec?
 * TODO: pros and cons about candidates restriction.
 * TODO: Slides through Formatter too (ALIGN_BYTES). Take into account.
 */


#include "travex/dynamic_scheduler.hpp"
#include "travex/isa_uops.hpp"
#include <iterator>
#include <list>
#include "travex/bb_types.hpp"
#include "travex/debug.hpp"
#include <deque>

namespace travex::simulator {

    namespace {
        inline int8_t is_at_vwr(const std::vector<VwrSlot>& vwrs, int8_t vreg){
            for (size_t i = 0; i < vwrs.size(); ++i) 
                if (vwrs[i].vreg == vreg) 
                    return static_cast<int8_t>(i);

            return -1;
        }

        class SimpleScheduler : public DynamicScheduler {
            public:
                SimpleScheduler(std::unique_ptr<EvictionPolicy> policy, SimConfig cfg)
                    : DynamicScheduler(std::move(policy), cfg) {}

                std::vector<ConcreteUop> schedule(const DecodedBasicBlock &bb, const DynRegs &regs) override {

                    std::vector<ConcreteUop> result;
                    // Dynamic records are in program order (REC_SCALAR records are also ordered among themselves).
                    const DynReg* curr_reg = regs.data(); 
                    const DynReg* dyn_end = curr_reg + regs.size(); 

                    // If the basic block has no vector instructions, we can skip scheduling and return an empty vector.
                    if(!bb.has_vector)
                        return result;
                    
                    for(const auto& instr : std::get<MixedBlock>(bb.instructions)) {
                        if(auto* uop = std::get_if<AbstractUop>(&instr)) {
                            ConcreteUop concrete_uop = {};

                            concrete_uop.op = ConcreteOp::INVALID; 
                            concrete_uop.is_masked = uop->is_masked;
                            concrete_uop.mask_density = 0; // For the moment we ain't modeling mask ops so...
                            
                            // Process the abstract uop
                            switch(uop->op) {
                                case AbstractOp::LOAD: {
                                    // Handle load operations
                                    concrete_uop.op = ConcreteOp::MEM_TO_VWR;
                                    int8_t vwr_idx = allocate_vwr(uop->mem.vreg, true, false, result);
                                    concrete_uop.mem = {uop->mem.vreg, vwr_idx, uop->mem.access_type};
                                    result.push_back(concrete_uop);
                                    break;
                                }
                                case AbstractOp::STORE:{
                                    // Handle store operations
                                    concrete_uop.op = ConcreteOp::VWR_TO_MEM;
                                    int8_t vwr_idx = allocate_vwr(uop->mem.vreg, false, true, result);
                                    concrete_uop.mem = {uop->mem.vreg, vwr_idx, uop->mem.access_type};
                                    result.push_back(concrete_uop);
                                    break;
                                }
                                case AbstractOp::EXEC: {
                                    VfuOperand s1{}, s2{}, d{};
                                    if(uop->vfu.vs1 != -1){
                                        s1 = {
                                            VfuOperandKind::VWR,
                                            allocate_vwr(uop->vfu.vs1, false, true, result)
                                        };
                                        vwrs[static_cast<size_t>(s1.idx)].pinned = true;
                                    }

                                    if(uop->vfu.vs2 != -1){
                                        s2 = {
                                            VfuOperandKind::VWR,
                                            allocate_vwr(uop->vfu.vs2, false, true, result)
                                        };
                                        vwrs[static_cast<size_t>(s2.idx)].pinned = true;
                                    }

                                    bool is_merge = uop->is_masked && (vpu_status.sew() < static_cast<uint16_t>(vpu_status.sg));
                                    d = {
                                        VfuOperandKind::VWR,
                                        allocate_vwr(uop->vfu.vd, true, is_merge, result)
                                    };

                                    emit_exec(*uop, uop->vfu.alu_op, d, d, s1, s2, result);

                                    // Update vwrs
                                    if(uop->vfu.vs1 != -1) vwrs[static_cast<size_t>(s1.idx)].pinned = false;
                                    if(uop->vfu.vs2 != -1) vwrs[static_cast<size_t>(s2.idx)].pinned = false;
                                    break;
                                }
                                case AbstractOp::MASK_OP:
                                    // Handle mask operations. Not done for the moment.
                                    break;
                                case AbstractOp::SLIDE:{  
                                    /** 
                                     * Mainly 2 cases: SW < SG, which is handled by the shuffler and 
                                     * SEW >= SG, which is handled by the VFU. 
                                     */
                                    if(vpu_status.sew() < static_cast<uint16_t>(vpu_status.sg)) {
                                        VfuOperand vs = {
                                            VfuOperandKind::VWR,
                                            allocate_vwr(uop->slide.vs, false, true, result)
                                        };
                                        vwrs[static_cast<size_t>(vs.idx)].pinned = true;

                                        VfuOperand vd = {
                                            VfuOperandKind::VWR,
                                            allocate_vwr(uop->slide.vd, true, uop->is_masked, result)
                                        };
                                        VfuOperand none = {VfuOperandKind::NONE, -1};
                                        emit_exec(*uop, AluOp::OP_SHIFT, vd, vd, vs, none, result);

                                        vwrs[static_cast<size_t>(vs.idx)].pinned = false;

                                    } else {
                                        TileShufflerMode mode;
                                        switch (uop->slide.mode)
                                        {
                                            case ShufflerMode::SLIDE_UP:
                                                mode = TileShufflerMode::SHIFT_UP;
                                                break;
                                            case ShufflerMode::SLIDE_DOWN:
                                                mode = TileShufflerMode::SHIFT_DOWN;
                                                break;
                                            default:
                                                throw std::runtime_error(
                                                    "[DynamicScheduler] Invalid TileShufflerMode.");
                                        }

                                        int8_t src_idx = is_at_vwr(vwrs, uop->slide.vs);
                                        if(src_idx >= 0){ // It is at vwr thus.
                                            ep->on_access(src_idx, false);

                                            vwrs[static_cast<size_t>(src_idx)].pinned = true;

                                            int8_t dst_idx = allocate_vwr(uop->slide.vd, true, false, result);
                                            concrete_uop.op = ConcreteOp::VWR_TO_VWR;
                                            concrete_uop.vwr_to_vwr = {src_idx, dst_idx, mode, static_cast<uint8_t>(uop->slide.offset)};
                                            result.push_back(concrete_uop);

                                            vwrs[static_cast<size_t>(src_idx)].pinned = false;
                                        } else {
                                            int8_t dst_idx = allocate_vwr(uop->slide.vd, true, false, result);
                                            concrete_uop.op = ConcreteOp::VRF_TO_VWR;
                                            concrete_uop.vrf_to_vwr = {uop->slide.vs, dst_idx, mode, static_cast<uint8_t>(uop->slide.offset)};
                                            result.push_back(concrete_uop);
                                        }
                                    }
                                    break;
                                } 
                                case AbstractOp::VSETVL:
                                    if(curr_reg >= dyn_end)
                                        throw std::runtime_error("[DynamicScheduler] Vtype register not found.");
                                    if(curr_reg->type != DynRegType::REC_VTYPE) 
                                        throw std::runtime_error("[DynamicScheduler] Vtype register received out of order.");

                                    vpu_status.vtype = curr_reg->vtype.vtype & 0x1FF;
                                    vpu_status.vl = (curr_reg->vtype.vl_b << 3) / vpu_status.sew();

                                    concrete_uop.op = ConcreteOp::VSETVL; 
                                    result.push_back(concrete_uop);

                                    if(debug::is_enabled())
                                        debug::log("DYN_SCHED", "VSETVL: vl=" + std::to_string(vpu_status.vl) +
                                                ", sew=e" + std::to_string(vpu_status.sew()) +
                                                ", lmul=" + std::to_string(vpu_status.lmul()) +
                                                ", vta=" + std::to_string(vpu_status.vta()) +
                                                ", vma=" + std::to_string(vpu_status.vma()) +
                                                ", vill=" + std::to_string(vpu_status.vill()));

                                    ++curr_reg;
                                    break;
                                default:
                                    throw std::invalid_argument("Unknown abstract uop operation");
                            }
                        } 
                        /** 
                         * Otherwise, it's a RaveInstruction, which we can ignore for scheduling purposes
                         * for the moment.  
                         */
                    }
                    
                    return result;
                }
        };

        class FifoPolicy : public EvictionPolicy {
            private:
                std::list<int8_t> fifo_queue;
                std::vector<std::list<int8_t>::iterator> vwr_to_queue_pos; // Maps VWR index to its position in the FIFO queue
            public:
                FifoPolicy(size_t num_vwrs)
                    : EvictionPolicy(num_vwrs),
                      vwr_to_queue_pos(num_vwrs, fifo_queue.end()) {}

                void on_access(int8_t vwr_idx, bool is_insert) override {
                    if(is_insert) {
                        size_t idx = static_cast<size_t>(vwr_idx);
                        /** 
                         * We need to ensure that the VWR is not already in the queue as it would cause
                         * an invalid architectural vreg state (if on_evict is not called we would think
                         * that it has not been evicted and thus has not been written back in the 
                         * VRF). 
                         */
                        if(vwr_to_queue_pos[idx] != fifo_queue.end()) 
                            throw std::runtime_error("[FifoPolicy] Duplicate VWR insertion without eviction.");
                        
                        fifo_queue.push_back(vwr_idx);
                        vwr_to_queue_pos[idx] = std::prev(fifo_queue.end());
                    }
                }
                void on_evict(int8_t vwr_idx) override {
                    auto& it = vwr_to_queue_pos[static_cast<size_t>(vwr_idx)];
                    if(it != fifo_queue.end()) {
                        fifo_queue.erase(it);
                        it = fifo_queue.end();
                    }
                }

                /** candidates is an ordered vector. */
                int8_t select_victim(const std::vector<int8_t>& candidates) override {
                    for(int8_t vwr_idx : fifo_queue) {
                        for(int8_t candidate : candidates) {
                            if(vwr_idx == candidate) {
                                return vwr_idx;
                            }
                            if(candidate > vwr_idx) break;
                        }
                    }
                    return -1; // No valid victim found
                }
        };
    } // namespace

    /** 
     * Helper function to ºensure a vreg is present in a VWR, emitting needed
     * ConcreteUops for eviction and fetching(only if wanted).
     * 
     * fetch_from_vrf: If true, fetch the vreg from VRF to VWR on a miss. If false, 
     * assume the vreg may arrive in the VWR through other means (e.g., a STORE operation).
     * 
     * Slide operations are not handled here, as they might require special moving throughout
     * the shuffler, which is not modeled in this function. 
     */          
    int8_t DynamicScheduler::allocate_vwr(int8_t vreg, bool is_write, bool fetch_from_vrf,
                                        std::vector<ConcreteUop>& out, bool* was_hit) {
        /**
         * Check if vreg is already resident in a VWR, as in that case we don't 
         * need to evict or fetch it.
         */
        for (size_t i = 0; i < vwrs.size(); ++i) {
            if (vwrs[i].vreg == vreg) {
                if(was_hit != nullptr) *was_hit = true;
                vwrs[i].dirty |= is_write;
                ep->on_access(static_cast<int8_t>(i), false);
                return static_cast<int8_t>(i);
            }
        }

        /**
         * Miss: find a free VWR slot first (lower idx would be checked 
         * first)
         */
        int8_t target_idx = -1;
        for (size_t i = 0; i < vwrs.size(); ++i) {
            if (vwrs[i].vreg < 0) {
                target_idx = static_cast<int8_t>(i);
                break;
            }
        }

        /**
         * In case of no free slot, we need to select a non-pinned victim 
         * with help of the EvictionPolicy.
         */
        if (target_idx < 0) {
            std::vector<int8_t> candidates;
            candidates.reserve(vwrs.size());
            for (size_t i = 0; i < vwrs.size(); ++i) {
                if (!vwrs[i].pinned) {
                    candidates.push_back(static_cast<int8_t>(i));
                }
            }
            if (candidates.empty()) 
                throw std::runtime_error("[DynamicScheduler] All VWRs are pinned. Cannot evict one.");

            /** 
             * We suppose the eviction policy will return a valid index 
             * from the candidates list or -1 in case of error. However, 
             * we'll check just in case.
             */
            target_idx = ep->select_victim(candidates);
            if (target_idx < 0 || target_idx >= static_cast<int8_t>(vwrs.size())) 
                throw std::runtime_error("[DynamicScheduler] EvictionPolicy returned invalid VWR index");
            

            /**
             * Write back the victim if dirty before updating the current vreg
             * in the VWR. 
             */
            VwrSlot victim = vwrs[static_cast<size_t>(target_idx)];
            if (victim.dirty) {
                ConcreteUop wb_uop{};
                wb_uop.op = ConcreteOp::VWR_TO_VRF;
                wb_uop.vwr_to_vrf = {victim.vreg, target_idx};
                out.push_back(wb_uop);
            }
            ep->on_evict(target_idx);
        }

        /**
         * Fetch from VRF if required (e.g. STORE/EXEC reads, not LOAD)
         */
        if (fetch_from_vrf) {
            ConcreteUop fetch_uop{};
            if(was_hit != nullptr) *was_hit = false;
            fetch_uop.op = ConcreteOp::VRF_TO_VWR;
            fetch_uop.vrf_to_vwr = {vreg, target_idx, TileShufflerMode::BYPASS, 0};
            out.push_back(fetch_uop);
        }

        vwrs[static_cast<size_t>(target_idx)] = VwrSlot{vreg, is_write, false};
        ep->on_access(target_idx, true);
        return target_idx;
    }

    /**
     * Lowers an abstract EXEC uop into VFU_EXEC (and FORMATTER_EXEC
     * when is required).
     * 
     * It doesn't perform any allocation or moves, as it assumes the
     * VWR/reg indices are already assigned. Thus letting the decission
     * of allocation and moves to the scheduler, as it should be.
     * 
     * Note: Even when dst_old and dst might be the same operand here,
     * dst_old is passed separately so we could keep track of the real
     * dest.
     */
    std::vector<ConcreteUop> DynamicScheduler::emit_exec(const AbstractUop& uop, const AluOp& alu_op, VfuOperand dst,
                                            VfuOperand dst_old, VfuOperand src1, VfuOperand src2,
                                            std::vector<ConcreteUop>& out) {

        VfuOperand none = {VfuOperandKind::NONE, -1};

        const uint16_t density = uop.is_masked ? static_cast<uint16_t>(vpu_status.density) : 0;
        // TODO: Could we arrive at the case when vl != vl_when_density? I mean, IRL. How do we handle that?

        /** 
         * When the operation is masked and the SEW is equal or greater than the shuffler granularity, 
         * the some of the merges might be handled by the shuffler and VWR mask bits. Thus, we would not have to
         * worry about simple merges (mask, slideup...) here.
         * 
         * Remember that the shifts and slides are handled by the shifter when SEW < SG, which is before the 
         * VAU and doesn't involve extra latency, neither FORMATTER uop.
         */
        bool needs_merge;
        needs_merge = uop.is_masked && (vpu_status.sew() < static_cast<uint16_t>(vpu_status.sg)); 
        // TODO: Check if the AluOp needs to perform any kind of action through the formatter.

        if (needs_merge) {
            /**
             * If we need to merge, then we need to have to have the old_word on R1. Thus, we'll
             * need to perform an extra move.
             * 
             * uops flow when merging:
             * VFU_EXEC
             * VWR_TO_REG / REG_TO_REG / Nothing (if it old_dst is actually in R1)
             * FORMATTER_EXEC
             */

            // If we have more complex arith op we'll have to modify this.
            ConcreteUop exec{};
            exec.op = ConcreteOp::VFU_EXEC;
            exec.is_masked = uop.is_masked;
            exec.mask_density = density;
            // We move it to R2
            exec.vau = {alu_op, {VfuOperandKind::REG, 1}, src1, src2, none}; 
            out.push_back(exec);

            if(dst_old.kind == VfuOperandKind::REG) {
                /* When is not R1, then we'll need to move it to VWR and then to R1 */
                if(dst_old.idx != 0) { 
                    /** Although this is not valid we are using this for the moment, 
                     * considering that from RX you can move to RX.
                     */
                    ConcreteUop to_reg{};
                    to_reg.op = ConcreteOp::REG_TO_REG;
                    to_reg.reg_to_reg = {dst_old.idx, 0};
                    out.push_back(to_reg);
                }
            } else if (dst_old.kind == VfuOperandKind::VWR) {
                ConcreteUop to_reg{};
                to_reg.op = ConcreteOp::VWR_TO_REG;
                to_reg.vwr_to_reg = {dst_old.idx, 0 /*R1*/, 0};
                out.push_back(to_reg);
            }

            ConcreteUop fmt{};
            fmt.op = ConcreteOp::FORMATTER_EXEC;
            fmt.is_masked = uop.is_masked;
            fmt.mask_density = density;
            fmt.formatter = {FormatterOp::MERGE_ELEMENT, dst, true, true, false, false};
            out.push_back(fmt);
        } else {
            ConcreteUop exec{};
            exec.op = ConcreteOp::VFU_EXEC;
            exec.is_masked = uop.is_masked;
            exec.mask_density = density;
            exec.vau = {alu_op, dst, src1, src2, none};
            out.push_back(exec);
        }

        return out;
    }



    // [AI-generated] This function was generated by Gemini 4 Hydrogen.
    std::unique_ptr<DynamicScheduler> create_scheduler(const SimConfig& cfg) {
        auto policy = create_eviction_policy(cfg.eviction_policy, cfg.num_vwrs);
        if (cfg.scheduler == "Simple") {
            return std::make_unique<SimpleScheduler>(std::move(policy), cfg);
        }
        throw std::invalid_argument("Unknown scheduler: " + cfg.scheduler);
    }
    // [AI-generated] This function was generated by Gemini 4 Hydrogen.
    std::unique_ptr<EvictionPolicy> create_eviction_policy(const std::string& policy_name, size_t num_vwrs) { 
        if (policy_name == "FIFO") {
            return std::make_unique<FifoPolicy>(num_vwrs);
        }
       throw std::invalid_argument("Unknown eviction policy: " + policy_name);
    }

} // namespace travex::simulator