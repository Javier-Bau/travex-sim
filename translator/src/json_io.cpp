#include "travex/json_io.hpp"
#include "json11/json11.hpp"
#include <cerrno>
#include <cstring>
#include <fcntl.h>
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
            bb.pc_end = std::stoull(require_string(pc_obj, "end", pc_ctx), nullptr, 16);

            bb.exec_count = static_cast<uint64_t>(require_uint(metrics_obj, "execution_count", metrics_ctx));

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

} // namespace travex::translator
