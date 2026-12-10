#include "travex/json_io.hpp"
#include "json11/json11.hpp"
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <sys/stat.h>
#include <unistd.h>

namespace travex::translator {

    namespace {

        static void throw_error(const std::string& msg){
            throw std::runtime_error("[JSON_IO] " + msg + ": " + std::string(std::strerror(errno)));
        }

        static std::string read_file(const std::string& path) {
            int fd = ::open(path.c_str(), O_RDONLY);
            if (fd < 0) {
                throw_error("Error al abrir archivo");
            }

            struct stat st{};
            if (::fstat(fd, &st) < 0) {
                ::close(fd);
                throw_error("Error al leer metadatos de archivo");
            }

            std::string content(static_cast<size_t>(st.st_size), '\0'); // Iniciamos content con el tamaño del archivo a todo '\0'
            size_t total_read = 0;

            while (total_read < content.size()) {
                ssize_t n = ::read(fd, &content[total_read], content.size()-total_read);
                if (n < 0) {
                    if (errno == EINTR) continue; // Reintentar si interrumpe una señal
                    ::close(fd);
                    throw_error("Error al leer archivo");
                }
                if (n == 0) break; // EOF inesperado
                total_read += static_cast<size_t>(n);
            }

            ::close(fd);
            content.resize(total_read); // Por si el archivo es más pequeño al final.
            return content;
        }

        /** Validadores/wrappers para json 11 */ 

        /** ctx: Contexto para poder identificar el error. */
        const json11::Json& require_key(const json11::Json& obj, const std::string& key, const std::string& ctx) {
            if (!obj.is_object()) {
                throw std::runtime_error("[JSON_IO] Se esperaba un objeto JSON en " + ctx);
            }
            const auto& items = obj.object_items();
            auto it = items.find(key);
            if (it == items.end()) {
                throw std::runtime_error("[JSON_IO] Falta la clave '" + key + "' en " + ctx);
            }
            return it->second;
        }

        std::string require_string(const json11::Json& obj, const std::string& key, const std::string& ctx) {
            const auto& val = require_key(obj, key, ctx);
            if (!val.is_string()) {
                throw std::runtime_error("[JSON_IO] '" + key + "' debe ser string en " + ctx);
            }
            return val.string_value();
        }

        uint64_t require_uint(const json11::Json& obj, const std::string& key, const std::string& ctx) {
            const auto& val = require_key(obj, key, ctx);
            if (!val.is_number() || val.number_value() < 0) {
                throw std::runtime_error("[JSON_IO] '" + key + "' debe ser un entero positivo en " + ctx);
            }
            return static_cast<uint64_t>(val.number_value());
        }

        const std::vector<json11::Json>& require_array(const json11::Json& obj, const std::string& key, const std::string& ctx) {
            const auto& val = require_key(obj, key, ctx);
            if (!val.is_array()) {
                throw std::runtime_error("[JSON_IO] '" + key + "' debe ser un array en " + ctx);
            }
            return val.array_items();
        }

        const char* to_string(AbstractOp op) {
            switch (op) {
                case AbstractOp::MEM_TO_VWR: return "MEM_TO_VWR";
                case AbstractOp::VWR_TO_MEM: return "VWR_TO_MEM";
                case AbstractOp::VRF_TO_VWR: return "VRF_TO_VWR";
                case AbstractOp::VWR_TO_VRF: return "VWR_TO_VRF";
                case AbstractOp::VFU_EXEC:   return "VFU_EXEC";
                case AbstractOp::MASK_OP:    return "MASK_OP";
                case AbstractOp::SLIDE:      return "SLIDE";
                case AbstractOp::VSETVL:     return "VSETVL";
                default:                     return "INVALID";
            }
        }

        const char* to_string(AluOp op) {
            switch (op) {
                case AluOp::OP_ADD:  return "OP_ADD";
                case AluOp::OP_SUB:  return "OP_SUB";
                case AluOp::OP_MIN:  return "OP_MIN";
                case AluOp::OP_MAX:  return "OP_MAX";
                case AluOp::OP_AND:  return "OP_AND";
                case AluOp::OP_OR:   return "OP_OR";
                case AluOp::OP_XOR:  return "OP_XOR";
                case AluOp::OP_MUL:  return "OP_MUL";
                case AluOp::OP_MACC: return "OP_MACC";
                case AluOp::OP_REM:  return "OP_REM";
                case AluOp::OP_DIV:  return "OP_DIV";
                default:             return "INVALID";
            }
        }

        const char* to_string(ShufflerMode mode) {
            switch (mode) {
                case ShufflerMode::SLIDE_UP:   return "SLIDE_UP";
                case ShufflerMode::SLIDE_DOWN: return "SLIDE_DOWN";
                case ShufflerMode::BROADCAST:  return "BROADCAST";
                default:                       return "INVALID";
            }
        }

        const char* to_string(MemAccessType access) {
            switch (access) {
                case MemAccessType::UNIT_STRIDE: return "UNIT_STRIDE";
                case MemAccessType::STRIDED:     return "STRIDED";
                case MemAccessType::INDEXED:     return "INDEXED";
                default:                         return "INVALID";
            }
        }

        json11::Json insn_to_json(const RaveInstruction& insn) {
            json11::Json::array src_arr;
            src_arr.reserve(insn.src_regs.size());
            for (uint8_t r : insn.src_regs) {
                src_arr.push_back(static_cast<int>(r));
            }
            return json11::Json::object{
                {"type", "scalar"},
                {"disasm", insn.disasm},
                {"kind", insn.kind},
                {"dst_reg", static_cast<int>(insn.dst_reg)},
                {"src_regs", std::move(src_arr)}
            };
        }

        json11::Json uop_to_json(const AbstractUop& uop) {
            json11::Json::object obj{
                {"type", "uop"},
                {"op", to_string(uop.op)},
                {"is_masked", uop.is_masked}
            };

            switch (uop.op) {
                case AbstractOp::MEM_TO_VWR:
                case AbstractOp::VWR_TO_MEM:
                    obj["vreg"] = static_cast<int>(uop.mem.vreg);
                    obj["access_type"] = to_string(uop.mem.access_type);
                    break;
                case AbstractOp::VRF_TO_VWR:
                case AbstractOp::VWR_TO_VRF:
                    obj["vreg"] = static_cast<int>(uop.vrf_vwr.vreg);
                    break;
                case AbstractOp::VFU_EXEC:
                    obj["alu_op"] = to_string(uop.vfu.alu_op);
                    obj["vd"] = static_cast<int>(uop.vfu.vd);
                    obj["vs1"] = static_cast<int>(uop.vfu.vs1);
                    obj["vs2"] = static_cast<int>(uop.vfu.vs2);
                    break;
                case AbstractOp::SLIDE:
                    obj["mode"] = to_string(uop.slide.mode);
                    obj["vd"] = static_cast<int>(uop.slide.vd);
                    obj["vs"] = static_cast<int>(uop.slide.vs);
                    obj["offset"] = uop.slide.offset;
                    break;
                case AbstractOp::VSETVL:
                case AbstractOp::MASK_OP:
                default:
                    break;
            }
            return obj;
        }

        json11::Json bb_to_json(const DecodedBasicBlock& bb) {
            std::ostringstream pc_hex;
            pc_hex << "0x" << std::hex << bb.pc_start;

            json11::Json::array insns_arr;
            std::visit([&insns_arr](const auto& block) {
                insns_arr.reserve(block.size());
                for (const auto& item : block) {
                    using ItemT = std::decay_t<decltype(item)>;
                    if constexpr (std::is_same_v<ItemT, RaveInstruction>) {
                        insns_arr.push_back(insn_to_json(item));
                    } else {
                        std::visit([&insns_arr](const auto& elem) {
                            using ElemT = std::decay_t<decltype(elem)>;
                            if constexpr (std::is_same_v<ElemT, RaveInstruction>) {
                                insns_arr.push_back(insn_to_json(elem));
                            } else {
                                insns_arr.push_back(uop_to_json(elem));
                            }
                        }, item);
                    }
                }
            }, bb.instructions);

            return json11::Json::object{
                {"id", static_cast<int>(bb.id)},
                {"pc_start", pc_hex.str()},
                {"has_vector", bb.has_vector},
                {"instructions", std::move(insns_arr)}
            };
        }

        int write_json_file(const json11::Json& json_obj, const std::string& output_file) {
            std::ofstream out(output_file);
            if (!out.is_open()) {
                return -1;
            }
            out << json_obj.dump() << '\n';
            return out.good() ? 0 : -1;
        }

    } // namespace
    
    RaveAnalysis load_rave_analysis(const std::string& path) {

        std::string content = read_file(path);
        std::string err;

        json11::Json root = json11::Json::parse(content, err);
        if (!err.empty()) {
            throw std::runtime_error("[JSON_IO] Error de sintaxis JSON: " + err);
        }

        RaveAnalysis analysis;
        analysis.binary = require_string(root, "binary", "root");

        const auto& nodes_json = require_array(root, "nodes", "root");
        analysis.nodes.reserve(nodes_json.size());

        for (size_t i = 0; i < nodes_json.size(); ++i) {
            const std::string bb_ctx = "nodes[" + std::to_string(i) + "]";
            const auto& node = nodes_json[i];

            BasicBlock bb;
            bb.id = static_cast<uint32_t>(require_uint(node, "id", bb_ctx));

            const auto& pc_obj = require_key(node, "pc", bb_ctx);
            const std::string pc_ctx = bb_ctx + ".pc";
            const auto& metrics_obj = require_key(node, "metrics", bb_ctx);
            const std::string metrics_ctx = bb_ctx + ".metrics";

            // If the number of vector instructions == 0, then we wont have to convert it to uops.
            bb.has_vector = require_uint(require_key(metrics_obj, "instructions", bb_ctx), "vector", bb_ctx) > 0;
            
            bb.pc_start = std::stoull(require_string(pc_obj, "start", pc_ctx), nullptr, 16);

            const auto& insns_json = require_array(node, "instructions", bb_ctx);
            bb.instructions.reserve(insns_json.size());
            const std::string insn_ctx = bb_ctx + ".instructions";

            for (const auto& insn_obj : insns_json) {
                const auto& tuple = insn_obj.array_items();
                if(!insn_obj.is_array() || tuple.size() < 4) {
                    throw std::runtime_error("[JSON_IO] Se esperaba un array con 4 elementos en " + insn_ctx);
                }

                if(!tuple[0].is_string() || !tuple[1].is_number() ||
                   !tuple[2].is_array() || !tuple[3].is_array()) {
                    throw std::runtime_error("[JSON_IO] Formato de instrucción inválido en " + insn_ctx);
                }

                RaveInstruction insn;
                insn.disasm = tuple[0].string_value();
                insn.kind = tuple[1].int_value();

                const auto& dst_arr = tuple[2].array_items();
                if(!dst_arr.empty()) 
                    insn.dst_reg = static_cast<int16_t>(dst_arr[0].int_value());

                const auto& src_regs = tuple[3];
                insn.src_regs.reserve(src_regs.array_items().size());
                for(const auto& reg : src_regs.array_items()){
                    insn.src_regs.push_back(static_cast<uint8_t>(reg.int_value()));
                }
                bb.instructions.push_back(std::move(insn));
            }

            analysis.nodes.push_back(std::move(bb));
        }

        return analysis;
    }

    int dump_translated_bb(const DecodedBasicBlock& bb, const std::string& output_file) {
        return write_json_file(bb_to_json(bb), output_file);
    }

    int dump_translated_analysis(const std::string& binary,
                                 const std::vector<DecodedBasicBlock>& bbs,
                                 const std::string& output_file) {
        json11::Json::array nodes_arr;
        nodes_arr.reserve(bbs.size());
        for (const auto& bb : bbs) {
            nodes_arr.push_back(bb_to_json(bb));
        }

        json11::Json root = json11::Json::object{
            {"binary", binary},
            {"total_unique_bbs", static_cast<int>(bbs.size())},
            {"nodes", std::move(nodes_arr)}
        };
        return write_json_file(root, output_file);
    }

} // namespace travex::translator
