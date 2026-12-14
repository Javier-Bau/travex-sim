#include "travex/rvv_decoder.hpp"
#include <stdexcept>

namespace travex::translator {

    namespace {
        struct ParsedMnemonic {
            std::string_view base;
            std::string_view suffix;
        };

        ParsedMnemonic parse_mnemonic(std::string_view disasm) {
            const size_t space_pos = disasm.find_first_of(" \t");
            std::string_view full = (space_pos == std::string_view::npos) ? disasm : disasm.substr(0, space_pos);

            const size_t dot_pos = full.find('.');
            if (dot_pos == std::string_view::npos) {
                return {full, {}};
            }
            return {full.substr(0, dot_pos), full.substr(dot_pos + 1)};
        };

        constexpr uint8_t VREG_OFFSET = 64; // RAVE: 0..31 GPR, 32..63 FPR, 64..95 VRF

        int8_t find_first_vreg(const std::vector<uint8_t>& regs) {
            for (uint8_t r : regs) {
                if (r >= VREG_OFFSET) {
                    return static_cast<int8_t>(r);
                }
            }
            return -1;
        }

        /** Helper functions to build abstract uops */
        AbstractUop make_vrf_vwr(AbstractOp op, bool is_masked, int8_t vreg) {
            AbstractUop u{};
            u.op = op;
            u.is_masked = is_masked;
            u.vrf_vwr = {vreg};
            return u;
        }

        AbstractUop make_mem_uop(AbstractOp op, bool is_masked, int8_t vreg, MemAccessType access_type) {
            AbstractUop u{};
            u.op = op;
            u.is_masked = is_masked;
            u.mem = {vreg, access_type};
            return u;
        }

        AbstractUop make_exec_uop(bool is_masked, AluOp alu_op, int8_t vd, int8_t vs1, int8_t vs2) {
            AbstractUop u{};
            u.op = AbstractOp::VFU_EXEC;
            u.is_masked = is_masked;
            u.vfu = {alu_op, vd, vs1, vs2};
            return u;
        }

        AbstractUop make_slide_uop(bool is_masked, ShufflerMode mode, int8_t vd, int8_t vs, int32_t offset) {
            AbstractUop u{};
            u.op = AbstractOp::SLIDE;
            u.is_masked = is_masked;
            u.slide = {mode, vd, vs, offset};
            return u;
        }

        /** Additional suffixes still pending; currently focused on .vv */
        // [[maybe_unused]] to suppress compiler warning
        int map_to_uops(const OpMetadata& meta, const RaveInstruction& insn, [[maybe_unused]] std::string_view suffix, std::vector<AbstractUop>* uops, bool is_masked = false) {
            if (!uops) return -1;
            uops->clear();

            const int8_t vdst = (insn.dst_reg >= 0) ? static_cast<int8_t>(insn.dst_reg) : -1;

            switch (meta.family) {
                case InstFamily::ARITH: {
                    const auto* val = std::get_if<AluOp>(&meta.op);
                    if (!val || vdst < 0 || insn.src_regs.empty())
                        return -1; // Invalid operation or missing operands

                    // RAVE emits source registers in assembly order: e.g. vadd vd, vs2, vs1 -> src_regs = [vs2, vs1].
                    const int8_t vsrc1 = static_cast<int8_t>(insn.src_regs[0]);
                    const bool has_two_srcs = insn.src_regs.size() >= 2 && insn.src_regs[1] >= VREG_OFFSET;
                    const int8_t vsrc2 = has_two_srcs ? static_cast<int8_t>(insn.src_regs[1]) : -1;

                    uops->reserve(has_two_srcs ? 4 : 3);
                    uops->push_back(make_vrf_vwr(AbstractOp::VRF_TO_VWR, is_masked, vsrc1));
                    if (has_two_srcs) {
                        uops->push_back(make_vrf_vwr(AbstractOp::VRF_TO_VWR, is_masked, vsrc2));
                    }

                    uops->push_back(make_exec_uop(is_masked, *val, vdst, vsrc1, vsrc2));
                    uops->push_back(make_vrf_vwr(AbstractOp::VWR_TO_VRF, is_masked, vdst));
                    break;
                }
                case InstFamily::SLIDE: {
                    // Map slide operations
                    const auto* mode = std::get_if<ShufflerMode>(&meta.op);
                    if (!mode || vdst < 0 || insn.src_regs.empty())
                        return -1; // Invalid operation or missing operands

                    const int8_t vsrc1 = static_cast<int8_t>(insn.src_regs[0]);

                    // As dynamicly we could do it with just 2 mvs (VRF_TO_VWR, VWR_TO_VRF) if its 64 bits wide. Through abstract operations we don't know which moves we've got to do.
                    uops->reserve(1);
                    uops->push_back(make_slide_uop(is_masked, *mode, vdst, vsrc1, static_cast<int32_t>(meta.param)));
                    break;
                }
                case InstFamily::LOAD: {
                    // Map load operations
                    const auto* access_type_l = std::get_if<MemAccessType>(&meta.op);
                    if (!access_type_l || vdst < 0)
                        return -1; // Invalid operation or missing destination

                    uops->reserve(2);
                    uops->push_back(make_mem_uop(AbstractOp::MEM_TO_VWR, is_masked, vdst, *access_type_l));
                    uops->push_back(make_vrf_vwr(AbstractOp::VWR_TO_VRF, is_masked, vdst));
                    break;
                }
                case InstFamily::STORE: {
                    // Map store operations
                    const auto* access_type_s = std::get_if<MemAccessType>(&meta.op);
                    const int8_t vsrc1 = find_first_vreg(insn.src_regs);
                    if (!access_type_s || vsrc1 < 0)
                        return -1; // Invalid operation or missing vector source

                    uops->reserve(2);
                    uops->push_back(make_vrf_vwr(AbstractOp::VRF_TO_VWR, is_masked, vsrc1));
                    uops->push_back(make_mem_uop(AbstractOp::VWR_TO_MEM, is_masked, vsrc1, *access_type_s));
                    break;
                }
                case InstFamily::VSETVL: {
                    AbstractUop u{};
                    u.op = AbstractOp::VSETVL;
                    u.is_masked = false;
                    uops->push_back(u);
                    break;
                }
                default:
                    return -1; // Unsupported operation family
            }
            return 0;
        };
    }

    DecodedBasicBlock decode_basic_block(BasicBlock& bb){
        DecodedBasicBlock out;
        out.id = bb.id;
        out.pc_start = bb.pc_start;
        out.has_vector = bb.has_vector;

        if (!bb.has_vector) {
            // Move the internal vector buffer without touching or copying instructions
            out.instructions = std::move(bb.instructions);
            return out;
        }

        // If it is a BB with vector instructions, handle each instruction one by one.
        MixedBlock mixed;
        mixed.reserve(bb.instructions.size());
        for (const auto& insn : bb.instructions) {
            auto decoded = decode_instruction(insn);
            if (std::holds_alternative<RaveInstruction>(decoded)) {
                mixed.push_back(std::move(std::get<RaveInstruction>(decoded)));
            } else {
                auto& uops = std::get<std::vector<AbstractUop>>(decoded);
                for (auto& uop : uops) {
                    mixed.push_back(std::move(uop));
                }
            }
        }
        out.instructions = std::move(mixed);
        return out;
    }
    std::variant<RaveInstruction, std::vector<AbstractUop>> decode_instruction(const RaveInstruction& insn){
        if (insn.disasm.empty() || insn.disasm[0] != 'v') {
            return insn; // Scalar instruction
        }

        const auto [base, suffix] = parse_mnemonic(insn.disasm);
        const auto it = RVV_OP_TABLE.find(base);
        if (it == RVV_OP_TABLE.end()) {
            return insn; // Vector instruction not yet supported
        }

        const OpMetadata& meta = it->second;
        std::vector<AbstractUop> uops;

        if(map_to_uops(meta, insn, suffix, &uops) < 0) {
            // Shouldn't happen if the instruction is valid and supported
            throw std::runtime_error("Failed to map vector instruction to uops: " + insn.disasm);
        }
        
        return uops;
    }
} // namespace travex::translator
