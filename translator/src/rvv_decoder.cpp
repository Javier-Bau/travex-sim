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

        /** Faltaría diferentes suffix. Por el momento solo .vv */
        // [[maybe_unused]] para que no salga warning
        int map_to_uops(const OpMetadata& meta, [[maybe_unused]] std::string_view suffix, std::vector<AbstractUop> * uops, bool is_masked = false) {
            // TODO: Implement the mapping logic
            if (!uops) return -1;
            uops->clear();

            int8_t vsrc1 = 1, vsrc2 = 2, vdst = 3;
            switch (meta.family) {
                case InstFamily::ARITH: {
                    const auto* val = std::get_if<AluOp>(&meta.op);
                    if (!val)
                        return -1; // Invalid operation

                    uops->reserve(4);
                        
                    AbstractUop u1{AbstractOp::VRF_TO_VWR, is_masked};
                    u1.vrf_vwr = {vsrc1};
                    uops->push_back(u1);

                    AbstractUop u2{AbstractOp::VRF_TO_VWR, is_masked};
                    u2.vrf_vwr = {vsrc2};
                    uops->push_back(u2);

                    AbstractUop u3{AbstractOp::VFU_EXEC, is_masked};
                    u3.vfu = {*val, vdst, vsrc1, vsrc2};
                    uops->push_back(u3);

                    AbstractUop u4{AbstractOp::VWR_TO_VRF, is_masked};
                    u4.vrf_vwr = {vdst};
                    uops->push_back(u4);
                    break;
                }
                case InstFamily::SLIDE: {
                    // Map slide operations
                    const auto* mode = std::get_if<ShufflerMode>(&meta.op);
                    if (!mode)
                        return -1; // Invalid operation

                    // As dynamicly we could do it with just 2 mvs (VRF_TO_VWR, VWR_TO_VRF) if its 64 bits wide. Through abstract operations we don't know which moves we've got to do.
                    uops->reserve(1);
                    AbstractUop u{AbstractOp::SLIDE, is_masked};
                    u.slide = {*mode, vdst, vsrc1, static_cast<int32_t>(meta.param)};
                    uops->push_back(u);
                    break;
                }
                case InstFamily::LOAD: {
                    // Map load operations
                    const auto* access_type_l = std::get_if<MemAccessType>(&meta.op);
                    if(!access_type_l)
                        return -1; // Invalid operation

                    uops->reserve(2); 
                    uops->push_back({AbstractOp::MEM_TO_VWR, is_masked, vdst, *access_type_l});
                    uops->push_back({AbstractOp::VWR_TO_VRF, is_masked, vdst});
                    break;
                }
                case InstFamily::STORE: {
                    // Map store operations
                    const auto* access_type_s = std::get_if<MemAccessType>(&meta.op);
                    if(!access_type_s)
                        return -1; // Invalid operation

                    uops->reserve(2); 
                    uops->push_back({AbstractOp::VRF_TO_VWR, is_masked, vsrc1});
                    uops->push_back({AbstractOp::VWR_TO_MEM, is_masked, vsrc1, *access_type_s});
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
            // Mueve el buffer interno del vector sin tocar ni copiar instrucciones
            out.instructions = std::move(bb.instructions);
            return out;
        }

        // Si es un BB con instrucciones vectoriales, entonces hay que manejar cada instrucción 1 a 1.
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
            return insn; // Instrucción escalar
        }

        const auto [base, suffix] = parse_mnemonic(insn.disasm);
        const auto it = RVV_OP_TABLE.find(base);
        if (it == RVV_OP_TABLE.end()) {
            return insn; // Vectorial aún no soportada
        }

        const OpMetadata& meta = it->second;
        std::vector<AbstractUop> uops;

        if(map_to_uops(meta, suffix, &uops) < 0) {
            // Shouldn't happen if the instruction is valid and supported
            throw std::runtime_error("Failed to map vector instruction to uops: " + insn.disasm);
        }
        
        return uops;
    }
} // namespace travex::translator
