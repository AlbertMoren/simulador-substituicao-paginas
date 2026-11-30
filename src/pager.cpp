#include "pager.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

namespace {

// Remove espaços em branco do começo e do fim da linha
std::string trim_copy(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

// Converte string para inteiro garantindo que não sobrou texto inválido (ex: "7abc")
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

// Retorna o nome de exibição oficial do algoritmo para o resumo final
const char* algo_display_name(PageAlg algo) {
    switch (algo) {
        case PageAlg::FIFO:  return "FIFO";
        case PageAlg::LRU:   return "LRU";
        case PageAlg::OPT:   return "Ótimo";
        case PageAlg::CLOCK: return "Clock";
        case PageAlg::NRU:   return "NRU";
        case PageAlg::LFU:   return "LFU";
        case PageAlg::MFU:   return "MFU";
    }
    return "Desconhecido";
}

}  // namespace

bool PageSimulator::load_trace(const std::string& path) {
    std::error_code ec;
    if (std::filesystem::is_directory(path, ec)) {
        std::cerr << "Erro: '" << path << "' é um diretório, não um arquivo .trace.\n";
        return false;
    }

    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "Erro: não foi possível abrir o arquivo de referências '" << path << "'.\n";
        return false;
    }

    refs_.clear();
    std::string raw_line;
    int line_num = 0;

    while (std::getline(file, raw_line)) {
        ++line_num;

        // Remove comentários iniciados por # em qualquer posição da linha
        size_t comment_pos = raw_line.find('#');
        if (comment_pos != std::string::npos) {
            raw_line.erase(comment_pos);
        }

        std::string line = trim_copy(raw_line);
        if (line.empty()) {
            continue;
        }

        std::istringstream iss(line);
        std::string page_tok;
        iss >> page_tok;

        int page = -1;
        if (!parse_strict_int(page_tok, page) || page < 0) {
            std::cerr << "Erro na linha " << line_num << ": número de página inválido '"
                      << page_tok << "'.\n";
            return false;
        }

        // Sem letra explícita, o acesso é tratado como leitura (R)
        bool is_write = false;
        std::string mode_tok;
        if (iss >> mode_tok) {
            if (mode_tok == "R" || mode_tok == "r") {
                is_write = false;
            } else if (mode_tok == "W" || mode_tok == "w") {
                is_write = true;
            } else {
                std::cerr << "Erro na linha " << line_num << ": tipo de acesso inválido '"
                          << mode_tok << "'. Use R ou W.\n";
                return false;
            }

            // Rejeita tokens extras inesperados na mesma linha
            std::string extra_tok;
            if (iss >> extra_tok) {
                std::cerr << "Erro na linha " << line_num << ": token inesperado '"
                          << extra_tok << "'.\n";
                return false;
            }
        }

        refs_.push_back({page, is_write});
    }

    if (file.bad()) {
        std::cerr << "Erro de leitura ao processar o arquivo '" << path << "'.\n";
        return false;
    }

    return true;
}

bool PageSimulator::run(PageAlg algo, int num_frames) {
    if (num_frames < 1 || num_frames > 100000) {
        std::cerr << "Erro: o número de frames deve estar entre 1 e 100000.\n";
        return false;
    }

    // Reinicia os contadores, o ponteiro do Clock e todos os frames físicos
    algo_ = algo;
    num_frames_ = num_frames;
    clock_hand_ = 0;
    page_faults_ = 0;
    evictions_ = 0;
    disk_writes_ = 0;
    frames_.assign(num_frames_, Frame{});

    history_.clear();
    history_.reserve(refs_.size() + 1);

    // Salva o estado inicial (passo 0) com todos os frames livres para o modo visual
    StepSnapshot init_snap;
    init_snap.step = 0;
    init_snap.clock_hand = clock_hand_;
    init_snap.frames = frames_;
    history_.push_back(init_snap);

    for (size_t idx = 0; idx < refs_.size(); ++idx) {
        const int step = static_cast<int>(idx) + 1;
        const Access& ref = refs_[idx];

        // Verifica se a página já está residente na memória física (acerto / hit)
        int target_frame = -1;
        for (int i = 0; i < num_frames_; ++i) {
            if (frames_[i].page_id == ref.page) {
                target_frame = i;
                break;
            }
        }

        const bool hit = (target_frame != -1);
        bool evicted = false;
        int evicted_page = -1;
        bool disk_write = false;

        if (hit) {
            // Atualiza metadados de acesso sem alterar loaded_at nem sobrescrever bit M=1 prévio
            frames_[target_frame].last_used = step;
            frames_[target_frame].freq += 1;
            frames_[target_frame].bit_r = 1;
            if (ref.is_write) {
                frames_[target_frame].bit_m = 1;
            }
        } else {
            // Falta de página: procura primeiro o menor frame livre (0 .. N-1)
            ++page_faults_;
            int free_idx = -1;
            for (int i = 0; i < num_frames_; ++i) {
                if (frames_[i].is_free()) {
                    free_idx = i;
                    break;
                }
            }

            if (free_idx != -1) {
                target_frame = free_idx;
            } else {
                // Todos os frames estão ocupados: seleciona o frame vítima conforme o algoritmo
                ++evictions_;
                evicted = true;

                switch (algo_) {
                    case PageAlg::FIFO:  target_frame = victim_fifo();     break;
                    case PageAlg::LRU:   target_frame = victim_lru();      break;
                    case PageAlg::OPT:   target_frame = victim_opt(idx);   break;
                    case PageAlg::CLOCK: target_frame = victim_clock();    break;
                    case PageAlg::NRU:   target_frame = victim_nru();      break;
                    case PageAlg::LFU:   target_frame = victim_lfu();      break;
                    case PageAlg::MFU:   target_frame = victim_mfu();      break;
                }

                evicted_page = frames_[target_frame].page_id;

                // Se a página removida estava modificada (M = 1), contabiliza escrita em disco
                if (frames_[target_frame].bit_m == 1) {
                    disk_write = true;
                    ++disk_writes_;
                }
            }

            // Carrega a nova página no frame alvo reiniciando contador de frequência e bits R/M
            frames_[target_frame] = Frame{
                ref.page,
                step,
                step,
                1,
                1,
                ref.is_write ? 1 : 0
            };
        }

        // No NRU, zera o bit R de todas as páginas residentes após cada 4 referências (4ª, 8ª, 12ª...)
        if (algo_ == PageAlg::NRU && step % 4 == 0) {
            for (auto& frame : frames_) {
                if (!frame.is_free()) {
                    frame.bit_r = 0;
                }
            }
        }

        // Registra a fotografia completa deste passo para o modo --verbose e para o JSON
        StepSnapshot snap;
        snap.step = step;
        snap.page = ref.page;
        snap.is_write = ref.is_write;
        snap.hit = hit;
        snap.evicted = evicted;
        snap.evicted_page = evicted_page;
        snap.target_frame = target_frame;
        snap.disk_write = disk_write;
        snap.clock_hand = clock_hand_;
        snap.faults_so_far = page_faults_;
        snap.evictions_so_far = evictions_;
        snap.writes_so_far = disk_writes_;
        snap.frames = frames_;
        history_.push_back(std::move(snap));
    }

    return true;
}

void PageSimulator::print_verbose() const {
    if (refs_.empty()) return;

    // Calcula largura das colunas para manter o alinhamento em qualquer tamanho de traço
    const int total_steps = static_cast<int>(refs_.size());
    const int step_width = std::max(2, static_cast<int>(std::to_string(total_steps).size()));

    int max_page_width = 1;
    for (const auto& ref : refs_) {
        int len = static_cast<int>(std::to_string(ref.page).size());
        if (len > max_page_width) {
            max_page_width = len;
        }
    }

    for (const auto& snap : history_) {
        if (snap.step == 0) continue;

        std::cout << std::right << std::setw(step_width) << snap.step
                  << " ref=" << std::left << std::setw(max_page_width) << snap.page
                  << std::right << " [";

        for (int i = 0; i < num_frames_; ++i) {
            if (i > 0) std::cout << ' ';
            if (snap.frames[i].is_free()) {
                std::cout << std::setw(max_page_width) << '.';
            } else {
                std::cout << std::setw(max_page_width) << snap.frames[i].page_id;
            }
        }

        std::cout << "] ";
        if (snap.hit) {
            std::cout << "acerto\n";
        } else if (!snap.evicted) {
            std::cout << "falta\n";
        } else if (snap.disk_write) {
            std::cout << "falta (remove " << snap.evicted_page << ", escrita em disco)\n";
        } else {
            std::cout << "falta (remove " << snap.evicted_page << ")\n";
        }
    }
    std::cout << "\n";
}

void PageSimulator::print_summary() const {
    const int total_refs = static_cast<int>(refs_.size());
    const double fault_rate = (total_refs > 0) ? (100.0 * page_faults_) / total_refs : 0.0;

    std::cout << "Algoritmo: " << algo_display_name(algo_) << "\n"
              << "Frames: " << num_frames_ << "\n"
              << "Referências: " << total_refs << "\n"
              << "Faltas de página: " << page_faults_ << "\n"
              << "Taxa de faltas: " << std::fixed << std::setprecision(2) << fault_rate << "%\n"
              << "Evicções: " << evictions_ << "\n"
              << "Escritas em disco: " << disk_writes_ << "\n"
              << "Conjunto residente final:\n";

    // Calcula largura mínima de 3 caracteres por coluna (idêntico ao exemplo do enunciado)
    int max_digits = static_cast<int>(std::to_string(std::max(0, num_frames_ - 1)).size());
    for (const auto& frame : frames_) {
        if (!frame.is_free()) {
            int digits = static_cast<int>(std::to_string(frame.page_id).size());
            if (digits > max_digits) max_digits = digits;
        }
    }
    const int col_width = std::max(3, max_digits + 1);

    std::cout << "frame_ids:";
    for (int i = 0; i < num_frames_; ++i) {
        std::cout << std::right << std::setw(col_width) << i;
    }
    std::cout << "\n";

    std::cout << "page_ids: ";
    for (int i = 0; i < num_frames_; ++i) {
        if (frames_[i].is_free()) {
            std::cout << std::right << std::setw(col_width) << '.';
        } else {
            std::cout << std::right << std::setw(col_width) << frames_[i].page_id;
        }
    }
    std::cout << "\n";
}
