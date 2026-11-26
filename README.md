# simulador-substituicao-paginas

- **Misael (~50% — ~5h):** motor base de frames/parser `.trace` + 4 algoritmos (`FIFO`, `LRU`, `Clock`, `NRU`) + CLI (`--verbose` e resumo) + ponte HTTP (`server.py`).
- **Albert (~50% — ~5h):** 3 algoritmos (`Ótimo`, `LFU`, `MFU`) + Simulação Visual passo a passo (**Bônus** — `web/`) + arquivos `.trace` + experimento da Anomalia de Belady.

### Comparativo rápido de equilíbrio

| Critério | Misael | Albert |
| :--- | :--- | :--- |
| **Conceitos de SO** | Estrutura de frames, bits `R`/`M`, escritas em disco, `FIFO`, `LRU`, `Clock` e `NRU` | Lookahead futuro (`Ótimo`), frequência (`LFU`/`MFU`), Anomalia de Belady e localidade |
| **Código C++** | `pager.hpp`, `pager.cpp`, `algos_misael.cpp`, `main.cpp` | `algos_albert.cpp` (`opt`, `lfu`, `mfu`) |
| **Interface / Testes** | CLI (`./pager`) + `--verbose` + `server.py` (~35 linhas) | Frontend visual bônus (`web/`) + bateria `traces/` |
| **Tempo estimado** | ~5 horas | ~5 horas |

---

### Plano do Trabalho de SO — Substituição de Páginas (Misael & Albert — Divisão 50/50)

> **Repositório:** `simulador-substituicao-paginas`
> **Stack:** Motor e CLI em **C++17** (`./pager`) + Simulação Visual Bônus em **HTML/CSS/JS** (consumindo o executável C++ via `server.py` em Python).
>
> **Estrutura de arquivos (ZERO conflito no Git):**
> ```text
> simulador-substituicao-paginas/
> ├── src/
> │   ├── pager.hpp         (Contrato comum — travado juntos no início)
> │   ├── pager.cpp         (Misael: parser .trace, ciclo de acesso/evicção, bits R/M, stats e --verbose)
> │   ├── algos_misael.cpp  (Misael: seleção de vítima FIFO, LRU, Clock e NRU)
> │   ├── algos_albert.cpp  (Albert: seleção de vítima Ótimo, LFU e MFU)
> │   └── main.cpp          (Misael: CLI ./pager --algo ... --frames ... --trace ... [--verbose] [--json])
> ├── server.py             (Misael: mini servidor que roda ./pager --json e entrega os passos pra web)
> ├── web/                  (Albert: index.html, style.css, app.js — simulador visual passo a passo [BÔNUS])
> ├── traces/               (Albert: silberschatz2001.trace, belady.trace, escritas.trace + extras)
> ├── DECISOES.md           (Ambos: cada um documenta sua parte + tabela de Belady)
> └── README.md             (Ambos: instruções de compilação e execução)
> ```
>
> ---
>
> **Obrigações do Misael (~50% — Motor Base, FIFO/LRU/Clock/NRU, CLI e Ponte JSON):**
> 1. **Parser `.trace` e Motor de Frames (`src/pager.cpp`):**
>    - Lê `<pagina> [R|W]` (sem letra = `R`; ignora linhas em branco e `#`).
>    - Página nova ocupa sempre o **menor frame livre** (`0 .. N-1`); quando cheio, ocupa o frame da vítima (`evicções = faltas - frames` quando `faltas > frames`).
>    - Contabiliza faltas, taxa de faltas (`%` com 2 casas), evicções e **escritas em disco** (evicção de página com `M = 1`; residentes no fim não contam).
>    - Atualiza metadados a cada referência (`loaded_at`, `last_used`, `freq`, `R = 1`, `M = 1` se `W`) e zera o bit `R` de todas as páginas residentes após cada 4 referências (4ª, 8ª, 12ª...) quando o algoritmo for `NRU`.
> 2. **4 Algoritmos (`src/algos_misael.cpp`):**
>    - **FIFO:** remove a página residente há mais tempo (`loaded_at` menor).
>    - **LRU:** remove a página com acesso mais antigo (`last_used` menor).
>    - **Clock (Segunda Chance):** ponteiro circular começa no frame `0` e só anda em evicções; zera `R = 1` ao passar até achar `R = 0`, substitui e avança o ponteiro `+1`.
>    - **NRU:** `classe = 2*R + M`; remove a menor classe (desempate por `loaded_at` mais antigo).
> 3. **CLI e Saída (`src/main.cpp`):**
>    - Interface exata do PDF: `./pager --algo <fifo|lru|opt|clock|nru|lfu|mfu> --frames <N> --trace <arquivo> [--verbose]`.
>    - Resumo final idêntico à pág. 3 do PDF (`frame_ids` e `page_ids`) e modo `--verbose` idêntico à pág. 6 (`passo`, `ref`, `[frames]`, `acerto`/`falta (remove X)` e indicação de escrita em disco).
> 4. **Ponte JSON (`--json` + `server.py`):** exporta o estado dos frames a cada passo em JSON para o frontend do Albert consumir (aceitando algoritmo, `frames` e conteúdo `.trace`).
> 5. **Documentação (`DECISOES.md` — Parte 1):** comentar código + descrever estrutura do descritor de frame/página, controle dos bits `R`/`M` e funcionamento de `FIFO`, `LRU`, `Clock` e `NRU`.
>
> ---
>
> **Obrigações do Albert (~50% — Ótimo/LFU/MFU, Simulação Visual Bônus, Traces e Anomalia de Belady):**
> 1. **3 Algoritmos (`src/algos_albert.cpp`):**
>    - **Ótimo (`opt`):** inspeciona as referências futuras (`step + 1` em diante) e remove a página cujo próximo acesso está mais distante (priorizando páginas que nunca mais serão acessadas); empate pela carga mais antiga (`loaded_at`).
>    - **LFU (`lfu`):** remove a página com menor contador de acessos desde que foi carregada (contador zera ao remover); empate por `loaded_at`.
>    - **MFU (`mfu`):** remove a página com maior contador de acessos desde que foi carregada; empate por `loaded_at`.
> 2. **Simulação Visual Passo a Passo — BÔNUS (`web/` — `index.html`, `style.css`, `app.js`):**
>    - Seleção de qualquer **algoritmo** (entre os 7), **número de frames** (`N >= 1`) e **arquivo `.trace`**.
>    - Exibição visual de todos os frames a cada referência (página residente, bits `R`/`M`, contador de frequência e ponteiro do `Clock`).
>    - Destaque claro de **acerto (hit)** ou **falta (fault)**, mostrando qual página entrou, qual página saiu e se houve escrita em disco.
>    - Controles para **Avançar**, **Voltar** (via snapshot), **Executar tudo / Reproduzir / Pausar** e **Reiniciar**, mais painel com as métricas acumuladas.
> 3. **Arquivos de Referência e Validação (`traces/`):**
>    - Montar `silberschatz2001.trace`, `belady.trace` e `escritas.trace` + validar se os 7 algoritmos batem exatamente com todas as tabelas de resultados esperados do PDF (págs. 3, 4 e 5).
> 4. **Documentação e Análise Experimental (`DECISOES.md` — Parte 2):**
>    - Comentar seu código + explicar `Ótimo`, `LFU`, `MFU` e arquitetura do visualizador.
>    - Executar todos os 7 algoritmos nos traços `silberschatz2001.trace` e `belady.trace` (3 e 4 frames), montar a tabela comparativa indicando quais sofrem a **Anomalia de Belady** e explicar o motivo teórico (propriedade de inclusão dos algoritmos de pilha vs FIFO/etc.) e o efeito da localidade de referência.
>
> ---
>
> **Fluxo no Git:**
> 1. **Início:** travamos `src/pager.hpp` e o formato do JSON na `main`. Com isso, os dois trabalham em paralelo sem um bloquear o outro.
> 2. **Branches:** `misael` e `albert` → Pull Request e merge na `main`.
> 3. **Apresentação (50/50):** Misael apresenta a estrutura de frames, bits `R`/`M`, escritas em disco, CLI (`--verbose`) e `FIFO`/`LRU`/`Clock`/`NRU`; Albert apresenta `Ótimo`/`LFU`/`MFU`, demonstra a Anomalia de Belady e mostra a Simulação Visual passo a passo ao vivo.
