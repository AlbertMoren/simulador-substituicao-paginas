#include "pager.hpp"

#include <algorithm>
#include <cctype>
#include <iostream>
#include <string>

#ifdef _WIN32
#include <windows.h>
#endif

namespace {

constexpr int MAX_FRAMES = 100000;

// Passa uma string para minúsculas para aceitar FIFO/fifo, LRU/lru, etc.
std::string to_lower_copy(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

// Converte string para inteiro garantindo que não sobrou texto inválido (ex: "3abc")
bool parse_strict_int(const std::string& token, int& out_value) {
    if (token.empty()) return false;
    try {
        size_t pos = 0;
        int val = std::stoi(token, &pos);
        if (pos != token.size()) return false;
        out_value = val;
        return true;
    } catch (...) {
        return false;
    }
}

// Converte o nome do algoritmo recebido em --algo para o enum PageAlg
bool parse_algorithm(const std::string& raw, PageAlg& out_algo) {
    const std::string s = to_lower_copy(raw);
    if (s == "fifo") {
        out_algo = PageAlg::FIFO;
    } else if (s == "lru") {
        out_algo = PageAlg::LRU;
    } else if (s == "opt" || s == "otimo") {
        out_algo = PageAlg::OPT;
    } else if (s == "clock") {
        out_algo = PageAlg::CLOCK;
    } else if (s == "nru") {
        out_algo = PageAlg::NRU;
    } else if (s == "lfu") {
        out_algo = PageAlg::LFU;
    } else if (s == "mfu") {
        out_algo = PageAlg::MFU;
    } else {
        return false;
    }
    return true;
}

void print_usage(const char* prog_name) {
    std::cout << "Uso:\n"
              << "  " << prog_name
              << " --algo <fifo|lru|opt|clock|nru|lfu|mfu> --frames <N> --trace <arquivo> [--verbose]\n";
}

// Exporta todos os snapshots da simulação em JSON para o servidor da interface visual (server.py)
void print_history_json(const PageSimulator& sim) {
    const auto& history = sim.get_history();
    std::cout << "[\n";

    for (size_t i = 0; i < history.size(); ++i) {
        const auto& snap = history[i];
        std::cout << "  {\n"
                  << "    \"step\": " << snap.step << ",\n"
                  << "    \"page\": " << snap.page << ",\n"
                  << "    \"is_write\": " << (snap.is_write ? "true" : "false") << ",\n"
                  << "    \"hit\": " << (snap.hit ? "true" : "false") << ",\n"
                  << "    \"evicted\": " << (snap.evicted ? "true" : "false") << ",\n"
                  << "    \"evicted_page\": " << snap.evicted_page << ",\n"
                  << "    \"target_frame\": " << snap.target_frame << ",\n"
                  << "    \"disk_write\": " << (snap.disk_write ? "true" : "false") << ",\n"
                  << "    \"clock_hand\": " << snap.clock_hand << ",\n"
                  << "    \"faults_so_far\": " << snap.faults_so_far << ",\n"
                  << "    \"evictions_so_far\": " << snap.evictions_so_far << ",\n"
                  << "    \"writes_so_far\": " << snap.writes_so_far << ",\n"
                  << "    \"frames\": [";

        for (size_t f = 0; f < snap.frames.size(); ++f) {
            const auto& fr = snap.frames[f];
            if (f > 0) std::cout << ", ";
            std::cout << "{\"page_id\": " << fr.page_id
                      << ", \"loaded_at\": " << fr.loaded_at
                      << ", \"last_used\": " << fr.last_used
                      << ", \"freq\": " << fr.freq
                      << ", \"bit_r\": " << fr.bit_r
                      << ", \"bit_m\": " << fr.bit_m << "}";
        }

        std::cout << "]\n"
                  << "  }" << (i + 1 < history.size() ? "," : "") << "\n";
    }

    std::cout << "]\n";
}

}  // namespace

int main(int argc, char* argv[]) {
#ifdef _WIN32
    // Configura UTF-8 no terminal do Windows para não quebrar os acentos da saída
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    if (argc == 1) {
        print_usage(argv[0]);
        return 1;
    }

    bool has_algo = false;
    bool has_frames = false;
    bool has_trace = false;
    bool verbose = false;
    bool json_mode = false;

    PageAlg algo = PageAlg::FIFO;
    int num_frames = 0;
    std::string trace_path;

    // Faz a leitura dos parâmetros da linha de comando em qualquer ordem
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];

        if (arg == "--help" || arg == "-h") {
            print_usage(argv[0]);
            return 0;
        } else if (arg == "--verbose") {
            verbose = true;
        } else if (arg == "--json") {
            json_mode = true;
        } else if (arg == "--algo") {
            if (i + 1 >= argc) {
                std::cerr << "Erro: faltou informar o valor de --algo.\n";
                return 1;
            }
            std::string val = argv[++i];
            if (!parse_algorithm(val, algo)) {
                std::cerr << "Erro: algoritmo desconhecido '" << val
                          << "'. Use fifo, lru, opt, clock, nru, lfu ou mfu.\n";
                return 1;
            }
            has_algo = true;
        } else if (arg == "--frames") {
            if (i + 1 >= argc) {
                std::cerr << "Erro: faltou informar o valor de --frames.\n";
                return 1;
            }
            std::string val = argv[++i];
            if (!parse_strict_int(val, num_frames) || num_frames < 1 || num_frames > MAX_FRAMES) {
                std::cerr << "Erro: --frames deve receber um inteiro entre 1 e "
                          << MAX_FRAMES << ".\n";
                return 1;
            }
            has_frames = true;
        } else if (arg == "--trace") {
            if (i + 1 >= argc) {
                std::cerr << "Erro: faltou informar o caminho do arquivo em --trace.\n";
                return 1;
            }
            trace_path = argv[++i];
            has_trace = true;
        } else {
            std::cerr << "Erro: argumento desconhecido '" << arg << "'. Use --help para ajuda.\n";
            return 1;
        }
    }

    if (!has_algo || !has_frames || !has_trace) {
        std::cerr << "Erro: os parâmetros --algo, --frames e --trace são obrigatórios.\n";
        print_usage(argv[0]);
        return 1;
    }

    PageSimulator sim;
    if (!sim.load_trace(trace_path)) {
        return 1;
    }

    if (!sim.run(algo, num_frames)) {
        return 1;
    }

    if (json_mode) {
        print_history_json(sim);
        return 0;
    }

    if (verbose) {
        sim.print_verbose();
    }
    sim.print_summary();

    return 0;
}
