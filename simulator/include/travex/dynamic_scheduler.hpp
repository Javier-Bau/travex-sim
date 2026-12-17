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

    using DynRegs = std::vector<DynReg>;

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
         * (If the policy eviction is OPT, it'll use the next_use_dist to decide which one to evict).
         */
        virtual int8_t select_victim(const std::vector<VwrSlot>& vwrs,
                                 const std::vector<int8_t>& candidates) = 0;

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

    /**
     * DynamicScheduler class is aware of the current state of vwrs, it may be able to
     * know if a vreg is in a vwr but it'll let the eviction policy decide which one to 
     * evict when needed (giving needed information to the policy). 
     * 
     * However, it is also able to decide to evict one specific vwr.
     */
    class DynamicScheduler {
    protected:
        uint8_t sg;                         // Shuffler Granularity. 0-> 8bits, 1-> 16bits, 2-> 32 bits, 3-> 64bits
        std::unique_ptr<EvictionPolicy> ep; // Eviction policy.
        std::vector<VwrSlot> vwrs;          // Current state of the vwrs.

    public:
        DynamicScheduler(uint8_t sg, std::unique_ptr<EvictionPolicy> policy, size_t k) : sg(sg), ep(std::move(policy)) {
            if (!ep) {
                throw std::invalid_argument("EvictionPolicy cannot be null");
            }
            if (k <= 0) {
                throw std::invalid_argument("Number of vwrs must be positive");
            }
            vwrs.assign(k, VwrSlot());
        }
        virtual ~DynamicScheduler() = default;

        virtual std::vector<ConcreteUop> schedule(const DecodedBasicBlock &bb, const DynRegs &uops) = 0;
    };

    std::unique_ptr<EvictionPolicy> create_eviction_policy(const std::string& policy_name, size_t num_vwrs);
    std::unique_ptr<DynamicScheduler> create_scheduler(const SimConfig& cfg); 
}