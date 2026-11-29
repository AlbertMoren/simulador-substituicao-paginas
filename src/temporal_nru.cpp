#include "pager.hpp"

// FIFO: remove a página que está residente na memória física há mais tempo (menor loaded_at)
int PageSimulator::victim_fifo() const {
    int escolhido = 0;

    for (int i = 1; i < num_frames_; ++i) {
        if (frames_[i].loaded_at < frames_[escolhido].loaded_at) {
            escolhido = i;
        }
    }

    return escolhido;
}

// LRU: remove a página cujo último acesso é o mais antigo (menor last_used)
int PageSimulator::victim_lru() const {
    int escolhido = 0;

    for (int i = 1; i < num_frames_; ++i) {
        if (frames_[i].last_used < frames_[escolhido].last_used ||
            (frames_[i].last_used == frames_[escolhido].last_used &&
             frames_[i].loaded_at < frames_[escolhido].loaded_at)) {
            escolhido = i;
        }
    }

    return escolhido;
}

// Segunda Chance (Clock): percorre a fila circular zerando R=1 até encontrar R=0
int PageSimulator::victim_clock() {
    while (frames_[clock_hand_].bit_r == 1) {
        frames_[clock_hand_].bit_r = 0;
        clock_hand_ = (clock_hand_ + 1) % num_frames_;
    }

    // Seleciona o frame com R=0 e avança o ponteiro uma posição para a próxima evicção
    int vitima = clock_hand_;
    clock_hand_ = (clock_hand_ + 1) % num_frames_;
    return vitima;
}

// NRU: classifica as páginas em 4 classes (2*R + M) e remove a de menor classe (desempate por loaded_at)
int PageSimulator::victim_nru() const {
    int escolhido = 0;
    int menor_classe = 2 * frames_[0].bit_r + frames_[0].bit_m;

    for (int i = 1; i < num_frames_; ++i) {
        int classe_atual = 2 * frames_[i].bit_r + frames_[i].bit_m;

        if (classe_atual < menor_classe ||
            (classe_atual == menor_classe &&
             frames_[i].loaded_at < frames_[escolhido].loaded_at)) {
            escolhido = i;
            menor_classe = classe_atual;
        }
    }

    return escolhido;
}
