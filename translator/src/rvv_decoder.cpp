#include "travex/rvv_decoder.hpp"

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
        }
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
        std::vector<AbstractUop> uops = map_to_uops(meta, suffix); // TODO
        return uops;
    }
} // namespace travex::translator
