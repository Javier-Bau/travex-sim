#pragma once
#include "travex/bb_types.hpp"
#include "travex/isa_uops.hpp"
#include <cstdint>
#include <memory>
#include <vector>
#include <stdexcept>

namespace travex::simulator {

    using DynRegs = std::vector<DynReg>;

    struct VwrSlot {
        int8_t vreg = -1;       // Architectural register idx
        bool   dirty = false;   // 1 if modified
        bool   pinned = false;  // 1 if the eviction Policy is not able to evict it
    };

    struct AllocationResult {
        int8_t vwr_idx;           // Index of the vwr where the vreg was allocated
        bool    hit;              // 1 if the vreg was actually in one of the vwr
        bool    evicted;          // 1 if one vwr was evicted to allocate the vreg
        int8_t  evicted_vreg;     // Architectural register idx evicted
        bool    writeback_needed; // 1 if the vreg evicted needs to be written in the SPM/VRF
    };

    /**
     * EvictionPolicy class is not aware of nothing less than the current state
     * of vwrs and the information related to it, e.g. depending on the policy it may
     * store the least recently used one.
     * 
     * See [docs/simulator/dynamic_scheduler.md] for details on eviction policies 
     * and how responsibilities are divided with DynamicScheduler.
     */
    class EvictionPolicy {
    protected:
        std::vector<VwrSlot> vwrs; // Current state of the vwrs
    public:
        EvictionPolicy(int8_t k) {
            if (k <= 0) 
                throw std::invalid_argument("Number of vwrs must be positive");
            
            vwrs.assign(static_cast<size_t>(k), VwrSlot{});
        };
        virtual ~EvictionPolicy() = default;

        /**
         * It tries to allocate one specific vreg into one vwr and if necessary it
         * will evict one vwr. 
         * 
         * It is important that whenever we are about to write in a vreg, even though
         * it may be already allocated in a vwr, we NEED to call this function to update the 
         * state of the eviction policy.
         */
        virtual AllocationResult allocate(int8_t vreg, bool is_write) = 0;
        
        /** 
         * It tries to evict one specific vwr. It may not be possible depending on the policy. 
         * Returns the index of the evicted vwr, or -1 if no vwr was evicted.
         */
        virtual int8_t evict(int8_t vreg) = 0;

        /** It tries to set one specific vreg as pinned, so it cannot be evicted by the policy. */
        void pin(int8_t vreg){
            for (auto &slot : vwrs) {
                if (slot.vreg == vreg) {
                    slot.pinned = true;
                    return;
                }
            }
            throw std::invalid_argument("vreg not found");
        }

        /** It tries to set one specific vreg as not pinned, so it can be evicted by the policy. */
        void unpin(int8_t vreg){
            for (auto &slot : vwrs) {
                if (slot.vreg == vreg) {
                    slot.pinned = false;
                    return;
                }
            }
            throw std::invalid_argument("vreg not found");
        }

        /** It finds the VWR index of a specific vreg in the vwrs. */
        int8_t find(int8_t vreg) const {
            for (size_t i = 0; i < vwrs.size(); ++i) {
                if (vwrs[i].vreg == vreg) {
                    return static_cast<int8_t>(i);
                }
            }
            return -1; // Not found
        }
    };

    /**
     * DynamicScheduler class is not aware of the current state of vwrs, it may be ablo only
     * to know if a vreg is in a vwr and to tell the EvictionPolicy to pin it, as for operating
     * with it.
     */
    class DynamicScheduler {
    protected:
        uint8_t sg;                         // Shuffler Granularity. 0-> 8bits, 1-> 16bits, 2-> 32 bits, 3-> 64bits
        std::unique_ptr<EvictionPolicy> ep; // Eviction policy.

    public:
        DynamicScheduler(uint8_t sg, std::unique_ptr<EvictionPolicy> policy) : sg(sg), ep(std::move(policy)) {
            if (!ep) {
                throw std::invalid_argument("EvictionPolicy cannot be null");
            }
        }
        virtual ~DynamicScheduler() = default;

        virtual std::vector<ConcreteUop> schedule(const DecodedBasicBlock &bb, const DynRegs &uops) = 0;
    };

    std::unique_ptr<EvictionPolicy> create_eviction_policy(const std::string& policy_name, int8_t num_vwrs);
    std::unique_ptr<DynamicScheduler> create_scheduler(const SimConfig& cfg); 
}