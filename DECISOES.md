# Decisões de Implementação

Resumo das estruturas, algoritmos e testes realizados no simulador de substituição de páginas.

---

## 1. Estrutura de Frames, Bits R/M e Algoritmos Temporais

*(Parte do Misael:*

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
