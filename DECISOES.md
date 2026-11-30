# Decisões de Implementação

Resumo das estruturas, algoritmos e testes realizados no simulador de substituição de páginas.

---

## 1. Estrutura de Frames, Bits R/M e Algoritmos Temporais

Todo o núcleo da gerência de memória virtual foi concentrado na classe `PageSimulator` (`src/pager.hpp`, `src/pager.cpp` e `src/temporal_nru.cpp`), garantindo que a CLI (`--verbose` e resumo final) e a simulação visual consumam exatamente as mesmas regras:

```text
           ┌─────────────────────────────────────────────┐
           │   Arquivos de Referência (.trace) / Upload  │
           └──────────────────────┬──────────────────────┘
                                  │
                                  ▼
┌─────────────────────────────────────────────────────────────────┐
│ 1. Motor de Paginação (C++17: PageSimulator)                    │
│    • Controle de frames físicos, bits R/M e escritas em disco   │
│    • Políticas: FIFO, LRU, Ótimo, Clock, NRU, LFU e MFU         │
│    • Registro de fotografias a cada passo (StepSnapshot)        │
└───────────────┬────────────────────────────────┬────────────────┘
                │                                │
                ▼                                ▼
┌──────────────────────────────┐  ┌───────────────────────────────┐
│ 2. Interface CLI (main.cpp)  │  │ 3. Ponte de Snapshots JSON    │
│    • Resumo oficial e        │  │    (--json + server.py)       │
│      modo --verbose          │  └──────────────┬────────────────┘
└──────────────────────────────┘                 │ HTTP POST /simulate
                                                 ▼
                                  ┌───────────────────────────────┐
                                  │ 4. Simulação Visual (web/)    │
                                  │    HTML5 + CSS3 + JS puro     │
                                  └───────────────────────────────┘
```

### Estruturas de dados (`src/pager.hpp`)

Cada moldura da memória física (`0 .. N-1`) é mapeada pela `struct Frame`, que reúne todos os metadados exigidos pelos sete algoritmos de substituição:

```cpp
struct Frame {
    int page_id = -1;    // -1 indica frame livre
    int loaded_at = -1;  // passo em que foi carregada (FIFO e desempate geral)
    int last_used = -1;  // passo do último acesso (LRU)
    int freq = 0;        // acessos desde a carga atual (LFU / MFU)
    int bit_r = 0;       // bit de referência R (Clock / NRU)
    int bit_m = 0;       // bit de modificação M (NRU / escritas em disco)

    bool is_free() const { return page_id == -1; }
};
```

Além de `Frame`, usamos mais duas structs auxiliares para entrada e comunicação com a interface visual:
- **`Access`:** armazena `page` (número da página virtual) e `is_write` (`false` para leitura `R` e `true` para escrita `W`).
- **`StepSnapshot`:** registra a fotografia completa de cada passo (`step`, `page`, `is_write`, `hit`, `evicted`, `evicted_page`, `target_frame`, `disk_write`, posição do ponteiro `clock_hand`, contadores acumulados `faults_so_far`/`evictions_so_far`/`writes_so_far` e uma cópia de `frames`).

- **Alocação física:** os frames ficam em um `std::vector<Frame> frames_` de tamanho fixo `num_frames_`. Como o número de frames é pequeno, a busca por acerto (*hit*) ou pelo menor frame livre (`is_free()`) é direta e preserva a ordem física `0 .. N-1` exigida na listagem do conjunto residente final.
- **Ciclo de acesso, bits `R`/`M` e escritas em disco (`src/pager.cpp`):**
  - **Parser `.trace`:** ignora linhas em branco e comentários `#`, lendo `<pagina> [R|W]` (quando a letra é omitida, assume leitura `R`).
  - **Acerto (*Hit*):** atualiza `last_used = step`, incrementa `freq` e marca `bit_r = 1`. Se o acesso for escrita (`W`), marca `bit_m = 1` (leituras subsequentes mantêm `bit_m = 1` caso a página já estivesse suja).
  - **Falta (*Page Fault*):** incrementa `page_faults_`. Se houver frame livre, ocupa sempre o de menor índice; caso contrário, incrementa `evictions_`, escolhe a vítima por `switch (algo_)` e verifica `bit_m`: se `bit_m == 1`, contabiliza uma **escrita em disco** (`disk_writes_++`). Páginas sujas ainda residentes no fim da simulação não entram na conta, conforme a regra do enunciado. Ao carregar a nova página, `loaded_at` e `last_used` recebem `step`, `freq` inicia em `1`, `bit_r` recebe `1` e `bit_m` recebe `1` apenas se o acesso for `W`.

### Algoritmos `FIFO`, `LRU`, `Clock` e `NRU` (`src/temporal_nru.cpp`)

- **FIFO (*First-In, First-Out*):** percorre `frames_` e escolhe a página com menor `loaded_at` (residente há mais tempo).
- **LRU (*Least Recently Used*):** escolhe a página com menor `last_used` (acesso mais antigo), desempatando por `loaded_at`.
- **Segunda Chance / Clock:** mantém o ponteiro circular `clock_hand_` iniciando em `0`, que só se move durante evicções. Ao procurar vítima, enquanto o frame apontado tiver `bit_r == 1`, zera `bit_r` e avança `(clock_hand_ + 1) % num_frames_`. Ao encontrar `bit_r == 0`, escolhe esse frame como vítima e avança o ponteiro uma posição para a próxima evicção.
- **NRU (*Not Recently Used*):** calcula `classe = 2 * bit_r + bit_m` (classes `0` a `3`) e remove a página da menor classe, desempatando pelo menor `loaded_at`. Ao final de cada múltiplo de 4 referências processadas (`step % 4 == 0`: 4ª, 8ª, 12ª...), o simulador zera `bit_r` de todas as páginas residentes.

### CLI, snapshots JSON, servidor local e decisões de organização

- **CLI (`src/main.cpp`):** valida estritamente os argumentos `--algo`, `--frames` e `--trace` em qualquer ordem, configura UTF-8 no console do Windows e aciona o modo detalhado (`--verbose`, exibindo `falta (remove X, escrita em disco)` quando uma vítima com `M = 1` é removida) e o resumo final.
- **Snapshots (`--json` em `src/main.cpp` e `StepSnapshot` em `src/pager.cpp`):** gera um JSON contendo o estado inicial (`step = 0`, frames vazios) seguido de um snapshot completo dos frames, ponteiro do `Clock` e métricas acumuladas a cada referência.
- **Servidor local (`server.py`):** entrega os arquivos da pasta `web/` no navegador, recompila o executável C++ automaticamente caso algum arquivo em `src/` mude e responde à rota `POST /simulate` chamando `pager --json`.
- **Organização e padrões:** para manter o código enxuto sem classes desnecessárias, a escolha da política de substituição (`PageAlg`) foi feita via `enum class` + `switch` em métodos isolados (forma simplificada inspirada na ideia de *Strategy*), e o histórico reversível dos passos foi implementado por snapshots completos por passo (`StepSnapshot`), permitindo que o botão *Voltar* restaure o estado exato sem recalcular operações.

---

## 2. Algoritmos Ótimo, LFU e MFU (`src/opt_freq.cpp`)

Nos três algoritmos, sempre que há empate entre páginas candidatas à remoção, a página escolhida é a que está na memória há mais tempo (menor valor de `loaded_at`), conforme a regra geral do enunciado.

- **Ótimo (`OPT`):** percorre a lista de acessos futuros (`refs_`) a partir de `indice_atual + 1` para descobrir quando cada página residente será usada novamente. Se uma página não aparecer mais até o fim do arquivo, ela recebe distância máxima (`refs_.size()`). O algoritmo remove a página com o próximo uso mais distante.
- **LFU (*Least Frequently Used*):** olha o contador `freq` de cada frame (que conta quantos acessos aquela página recebeu desde que entrou na memória e zera quando ela é removida) e escolhe o frame com o menor `freq`.
- **MFU (*Most Frequently Used*):** usa o mesmo contador `freq`, mas escolhe remover a página com o maior número de acessos acumulados.

---

## 3. Resultados nos Traços e Anomalia de Belady

Executamos todos os 7 algoritmos nos traços `silberschatz2001.trace` e `belady.trace` com **3 frames** e **4 frames**.

### Faltas de página em `silberschatz2001.trace` (20 acessos)

| Frames | FIFO | LRU | Ótimo | Clock | NRU | LFU | MFU |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **3 frames** | 15 | 12 | 9 | 14 | 10 | 13 | 15 |
| **4 frames** | 10 | 8 | 8 | 9 | 9 | 9 | 12 |

Nesse traço existe boa **localidade de referência** (páginas como `0`, `1`, `2` e `3` voltam a ser usadas várias vezes em intervalos curtos). Por isso, algoritmos que aproveitam o histórico recente de uso (`Ótimo`, `NRU` e `LRU`) tiveram bem menos faltas do que `FIFO` e `MFU`, e todos melhoraram ao subir de 3 para 4 frames.

### Faltas de página em `belady.trace` (12 acessos)

| Frames | FIFO | LRU | Ótimo | Clock | NRU | LFU | MFU |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **3 frames** | **9** | 10 | 7 | **9** | 10 | 10 | **9** |
| **4 frames** | **10** | 8 | 6 | **10** | 6 | 8 | **10** |

### Quais apresentaram a Anomalia de Belady e por quê?

Subindo de 3 para 4 frames no `belady.trace`, três algoritmos tiveram **aumento** no número de faltas (`9` para `10`): **`FIFO`**, **`Clock`** e **`MFU`**.

- **Por que sofrem a anomalia:** o `FIFO` olha apenas a ordem de chegada, podendo remover uma página logo antes de ela ser usada de novo; com 4 frames, o ciclo de substituições muda e causa mais trocas ruins. No `Clock`, quando todas as páginas estão com bit `R = 1`, o ponteiro dá a volta zerando todos os bits e acaba escolhendo a mais antiga, comportando-se igual ao `FIFO`. No `MFU`, remover páginas mais acessadas (e desempatar pela chegada mais antiga quando `freq` empata) também faz o conjunto residente de 3 frames não estar contido no de 4 frames.
- **Por que `LRU` e `Ótimo` nunca sofrem:** ambos são algoritmos de pilha (possuem a *propriedade de inclusão*), o que garante matematicamente que qualquer página presente na memória com $N$ frames também estará presente com $N + 1$ frames no mesmo instante. Assim, aumentar o número de frames nunca aumenta as faltas.

---

## 4. Simulação Visual Passo a Passo (`web/`)

Como atividade bônus, criamos uma página web separada em módulos pequenos:
- `simulator.js`: leitura do arquivo `.trace` e cálculo dos passos quando o servidor não está ativo;
- `ui.js`: desenho dos frames (mostrando página, entrada, último acesso, `freq`, bits `R`/`M` e ponteiro do `Clock`), fita de referências e métricas;
- `app.js`: controle dos botões **Avançar**, **Voltar** (restaurando o passo anterior pela lista de estados salvos), **Executar tudo**, **Reproduzir / Pausar** e **Reiniciar**, funcionando para qualquer algoritmo, quantidade de frames e arquivo `.trace` enviado pelo usuário.
