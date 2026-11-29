#include "pager.hpp"

int PageSimulator::victim_opt(size_t indice_atual) const {
    int escolhido = 0;
    size_t uso_mais_distante = 0;

    for (int i = 0; i < num_frames_; ++i) {
        size_t proximo_uso = refs_.size();
        for (size_t j = indice_atual + 1; j < refs_.size(); ++j) {
            if (refs_[j].page == frames_[i].page_id) {
                proximo_uso = j;
                break;
            }
        }

        if (i == 0 ||
            proximo_uso > uso_mais_distante ||
            (proximo_uso == uso_mais_distante && frames_[i].loaded_at < frames_[escolhido].loaded_at)) {
            escolhido = i;
            uso_mais_distante = proximo_uso;
        }
    }

    return escolhido;
}

int PageSimulator::victim_lfu() const {
    int escolhido = 0;

    for (int i = 1; i < num_frames_; ++i) {
        if (frames_[i].freq < frames_[escolhido].freq ||
            (frames_[i].freq == frames_[escolhido].freq &&
             frames_[i].loaded_at < frames_[escolhido].loaded_at)) {
            escolhido = i;
        }
    }

    return escolhido;
}

int PageSimulator::victim_mfu() const {
    int escolhido = 0;

    for (int i = 1; i < num_frames_; ++i) {
        if (frames_[i].freq > frames_[escolhido].freq ||
            (frames_[i].freq == frames_[escolhido].freq &&
             frames_[i].loaded_at < frames_[escolhido].loaded_at)) {
            escolhido = i;
        }
    }

    return escolhido;
}
