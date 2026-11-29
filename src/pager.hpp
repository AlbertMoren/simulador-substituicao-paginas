#pragma once

#include <string>
#include <vector>

// Algoritmos de substituição de páginas suportados pelo simulador
enum class PageAlg { FIFO, LRU, OPT, CLOCK, NRU, LFU, MFU };

// Representa uma referência de memória lida do arquivo .trace
struct Access {
    int page;
    bool is_write; // false = R (leitura), true = W (escrita)
};

// Descritor de controle de cada moldura de página (frame) na memória física
struct Frame {
    int page_id = -1;    // -1 indica frame livre
    int loaded_at = -1;  // passo em que foi carregada (FIFO e desempate geral)
    int last_used = -1;  // passo do último acesso (LRU)
    int freq = 0;        // acessos desde a carga atual (LFU / MFU)
    int bit_r = 0;       // bit de referência R (Clock / NRU)
    int bit_m = 0;       // bit de modificação M (NRU / escritas em disco)

    bool is_free() const { return page_id == -1; }
};

// Guarda o estado completo da simulação em cada passo (--verbose e interface web)
struct StepSnapshot {
    int step = 0;
    int page = -1;
    bool is_write = false;
    bool hit = false;
    bool evicted = false;
    int evicted_page = -1;
    int target_frame = -1;
    bool disk_write = false;
    int clock_hand = 0;
    int faults_so_far = 0;
    int evictions_so_far = 0;
    int writes_so_far = 0;
    std::vector<Frame> frames;
};

class PageSimulator {
private:
    int num_frames_ = 0;
    PageAlg algo_ = PageAlg::FIFO;
    int clock_hand_ = 0;
    int page_faults_ = 0;
    int evictions_ = 0;
    int disk_writes_ = 0;
    std::vector<Access> refs_;
    std::vector<Frame> frames_;
    std::vector<StepSnapshot> history_;

    // Métodos de seleção de vítima para cada política de substituição
    int victim_fifo() const;
    int victim_lru() const;
    int victim_clock();
    int victim_nru() const;

    int victim_opt(size_t current_idx) const;
    int victim_lfu() const;
    int victim_mfu() const;

public:
    bool load_trace(const std::string& path);
    bool run(PageAlg algo, int num_frames);
    void print_verbose() const;
    void print_summary() const;

    int get_num_frames() const { return num_frames_; }
    int get_page_faults() const { return page_faults_; }
    int get_evictions() const { return evictions_; }
    int get_disk_writes() const { return disk_writes_; }
    const std::vector<Access>& get_refs() const { return refs_; }
    const std::vector<Frame>& get_frames() const { return frames_; }
    const std::vector<StepSnapshot>& get_history() const { return history_; }
};
