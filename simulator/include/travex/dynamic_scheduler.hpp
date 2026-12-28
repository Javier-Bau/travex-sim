#pragma once
#include "travex/bb_types.hpp"
#include "travex/isa_uops.hpp"
#include "travex/config.hpp"
#include <cstdint>
#include <memory>
#include <vector>
#include <stdexcept>
#include <string>

namespace travex::simulator {

    struct VwrSlot {
        int8_t vreg = -1;       // Architectural register idx
        bool   dirty = false;   // 1 if modified
        bool   pinned = false;  // 1 if the eviction Policy is not able to evict it
    };

    /**
     * EvictionPolicy class is not aware of nothing less than the current state
     * of vwrs (which one was used last, etc.). However, it is not aware of the 
     * actual vreg stored in each vwr, it only knows the index of the vreg in the vwr.
     * 
     * It'll held responsabilities of deciding which vwr to evict when needed, given
     * enough information.
     * 
     * See [docs/simulator/DynamicScheduler.md] for details on eviction policies 
     * and how responsibilities are divided with DynamicScheduler.
     */
    class EvictionPolicy {
    protected:
        size_t num_vwrs;
    public:
        explicit EvictionPolicy(size_t num_vwrs) : num_vwrs(num_vwrs) {
            if (num_vwrs == 0) {
                throw std::invalid_argument("Number of vwrs must be positive");
            }
        }
        virtual ~EvictionPolicy() = default;

        /**
         * Whenever we access a vreg in a vwr we need to tell the eviction policy, so 
         * it can update its internal state to select the correct vwr to evict when
         * needed.
         */
        virtual void on_access(int8_t vwr_idx, bool is_insert) = 0;
        
        /** 
         * Whenever we need to evict one specific vwr we need to tell the eviction policy.
         */
        virtual void on_evict(int8_t vwr_idx) = 0;

        /**
         * It returns the index of the vwr that should be evicted according to the eviction policy.
         * (If the policy eviction is OPT, it'll use the next_use_dist to decide which one to evict).ç
         * 
         * It'll return -1 in case of error.
         * 
         * Note: Candidates must be ordered by increasing index. It is easy that we would match
         * this behavior unconsciously, but we should this restriction into account.
         */
        virtual int8_t select_victim(const std::vector<int8_t>& candidates) = 0;

        /**
         * Returns true if the eviction policy needs lookahead information to make decisions.
         */
        virtual bool needs_lookahead() const { return false; };

        /**
         * To not have to pass the next_use_dist every time we call select_victim, even though
         * not every EvictionPolicy needs it, we would have a method to set it when needed. Thus,
         * the eviction policy would be the one that decides if the scheduling is "Optimal" or
         * not.         * 
         * 
         * next_use_dist is a vector of distances to the next use of each vreg in the vwrs. If a 
         * vreg is not going to be used again (in a given context), its distance would be set to
         * -1, being possible for the eviction policy to decide to evict it.
         */
        virtual void set_next_use_dist(const std::vector<int32_t>&) {};
    };

    typedef struct {
        int32_t vlen_bits = 0;       // Current vector length in bits
        int32_t elen_bits = 0;       // Current element length in bits
        int32_t vl = 0;              // Current vector length (elems)
        int32_t vtype = 0x100;       // Current vtype (encoded) (SEW, LMUL, VTA, VMA, VILL) By default, VILL=1
        int32_t cpu_id = 0;          // Current CPU ID
        int32_t density = 0;         // Current mask density (popcount)
        int32_t vl_when_density = 0; // Current vl when density was computed
        int8_t sg = 64;              // Current shuffler granularity in bits (won't be dinamically changed, at least not currently).

        uint8_t lmul() const { return static_cast<uint8_t>(vtype & 0x7); }  // 0,1,...,7
        uint16_t sew() const { return static_cast<uint16_t>(8u << ((vtype >> 3) & 0x7)); } // We return directly the SEW in bits.
        bool vta() const { return (vtype >> 6) & 0x1; }
        bool vma() const { return (vtype >> 7) & 0x1; }
        bool vill() const { return (vtype >> 8) & 0x1; }
    } VPUStatus;

    /**
     * DynamicScheduler class is aware of the current state of vwrs, it may be able to
     * know if a vreg is in a vwr but it'll let the eviction policy decide which one to 
     * evict when needed (giving needed information to the policy). 
     * 
     * However, it is also able to decide to evict one specific vwr.
     */
    class DynamicScheduler {
    protected:
        std::unique_ptr<EvictionPolicy> ep; // Eviction policy.
        std::vector<VwrSlot> vwrs;          // Current state of the vwrs.
        /** 
         * Current status of the VPU (e.g., vlen, vtype, etc.) 
         * Shuffler granularity is also stored here, as it is a property of the VPU.
        */
        VPUStatus vpu_status;

        /**
         * Ensures `vreg` is present in a VWR, emitting VWR_TO_VRF (on dirty eviction)
         * and/or VRF_TO_VWR (when `fetch_from_vrf` is true on a miss) into `out`.
         * Returns the assigned VWR index.
         */
        int8_t allocate_vwr(int8_t vreg, bool is_write, bool fetch_from_vrf, std::vector<ConcreteUop>& out, bool* was_hit = nullptr);

        /**
         * Purely lowers an abstract EXEC uop into ConcreteUops (VFU_EXEC, and
         * VWR_TO_REG + FORMATTER_EXEC when masked merge is required) using the
         * already-assigned VWR indices, without performing any allocation or moves.
         */
        std::vector<ConcreteUop> emit_exec(const AbstractUop& uop, const AluOp& alu_op, VfuOperand dst,
                                            VfuOperand dst_old, VfuOperand src1, VfuOperand src2,
                                            std::vector<ConcreteUop>& out);

    public:
        explicit DynamicScheduler(std::unique_ptr<EvictionPolicy> policy, SimConfig cfg) : ep(std::move(policy)) {
            if (!ep) {
                throw std::invalid_argument("EvictionPolicy cannot be null");
            }
            if (cfg.num_vwrs <= 0) {
                throw std::invalid_argument("Number of vwrs must be positive");
            }
            vwrs.assign(cfg.num_vwrs, VwrSlot());

            vpu_status.vlen_bits = cfg.vlen;
            vpu_status.elen_bits = cfg.elen;
            vpu_status.sg = 8 << (cfg.shuffler_granularity);
        }
        virtual ~DynamicScheduler() = default;

        virtual std::vector<ConcreteUop> schedule(const DecodedBasicBlock &bb, const DynRegs &regs) = 0;
    };

    std::unique_ptr<EvictionPolicy> create_eviction_policy(const std::string& policy_name, size_t num_vwrs);
    std::unique_ptr<DynamicScheduler> create_scheduler(const SimConfig& cfg); 
} // namespace travex::simulator