# Simulador de Substituição de Páginas (Sistemas Operacionais — UFC)

Simulador didático de **algoritmos clássicos de substituição de páginas** na gerência de memória virtual de um sistema operacional, com suporte às políticas **FIFO**, **LRU**, **Ótimo (`OPT`)**, **Segunda Chance (`Clock`)**, **NRU**, **LFU** e **MFU**, interface de linha de comando (**CLI** com modo `--verbose`) e **Simulação Visual Passo a Passo** em navegador.

- **Equipe:**
  - Albert Moren — Matrícula: `515212`
  - Misael Lemos — Matrícula: `578823`
- **Decisões de Arquitetura, Estruturas e Análise Experimental (Belady):** consulte [DECISOES.md](DECISOES.md)

---

## Estrutura do Projeto

```text
simulador-substituicao-paginas/
├── src/
│   ├── pager.hpp         # Contrato central: Access, Frame, StepSnapshot e classe PageSimulator
│   ├── pager.cpp         # Parser .trace, ciclo Hit/Fault/Evicção, bits R/M, resumo e --verbose
│   ├── temporal_nru.cpp  # Políticas FIFO, LRU, Segunda Chance (Clock) e NRU
│   ├── opt_freq.cpp      # Políticas Ótimo (OPT), LFU e MFU
│   └── main.cpp          # CLI oficial (--algo, --frames, --trace, --verbose) e exportação --json
├── traces/
│   ├── silberschatz2001.trace  # Cadeia oficial de 20 acessos (Silberschatz et al., 2001)
│   ├── belady.trace            # Cadeia de 12 acessos para análise da Anomalia de Belady
│   └── escritas.trace          # Cadeia de 10 acessos com leituras (R) e escritas (W)
├── web/
│   ├── index.html        # Interface da Simulação Visual Passo a Passo (Bônus)
│   ├── style.css         # Estilos dos frames, fita de referências e indicadores
│   ├── simulator.js      # Fallback local caso o navegador seja aberto sem o servidor Python
│   ├── ui.js             # Renderização dos frames, bits R/M, ponteiro Clock e métricas
│   └── app.js            # Controles (Avançar, Voltar, Executar tudo, Reproduzir/Pausar, Reiniciar)
├── server.py             # Servidor HTTP local que integra a interface Web ao binário C++
├── DECISOES.md           # Documento técnico das decisões de implementação e resultados
└── README.md             # Guia de compilação e execução
```

---

## Pré-requisitos

- **Compilador C++17:** `g++` (GCC / MinGW-w64 / WinLibs no Windows, ou GCC/Clang no Linux/macOS).
- **Python 3.10+** *(opcional, usado apenas para iniciar o servidor local da Simulação Visual Web integrada ao C++)*.

---

## 1. Compilação

Na raiz do projeto, compile todos os módulos C++ gerando o executável `pager` (`pager.exe` no Windows):

**Windows (PowerShell / CMD):**
```powershell
g++ -std=c++17 -O2 -Wall -Wextra src/main.cpp src/pager.cpp src/temporal_nru.cpp src/opt_freq.cpp -o pager.exe
```

**Linux / macOS:**
```bash
g++ -std=c++17 -O2 -Wall -Wextra src/main.cpp src/pager.cpp src/temporal_nru.cpp src/opt_freq.cpp -o pager
```

*(Nota: caso inicie direto pelo `python server.py`, o script compila automaticamente o binário se ele ainda não existir ou se algum arquivo em `src/` tiver sido modificado.)*

---

## 2. Executando pela Linha de Comando (CLI)

Interface de execução:

```text
./pager --algo <ALGO> --frames <N> --trace <arquivo> [--verbose]
```

### Parâmetros Suportados na CLI

| Parâmetro | Descrição |
| :--- | :--- |
| `--algo <fifo\|lru\|opt\|clock\|nru\|lfu\|mfu>` | Define a política de substituição de páginas a simular. |
| `--frames <N>` | Define a quantidade de molduras físicas na RAM (inteiro `>= 1`). |
| `--trace <arquivo>` | Caminho do arquivo `.trace` com a cadeia de referências (`<pagina> [R\|W]`). |
| `--verbose` | *(Opcional)* Exibe linha a linha o passo, estado dos frames, remoções e escritas em disco. |
| `--help` / `-h` | *(Opcional)* Exibe instruções rápidas de uso da linha de comando. |

### Exemplos de execução

**Windows (PowerShell):**
```powershell
.\pager.exe --algo lru --frames 3 --trace traces/silberschatz2001.trace
.\pager.exe --algo lru --frames 3 --trace traces/silberschatz2001.trace --verbose
.\pager.exe --algo fifo --frames 3 --trace traces/belady.trace
.\pager.exe --algo fifo --frames 4 --trace traces/belady.trace
.\pager.exe --algo nru --frames 3 --trace traces/escritas.trace --verbose
```

**Linux / macOS:**
```bash
./pager --algo lru --frames 3 --trace traces/silberschatz2001.trace
./pager --algo lru --frames 3 --trace traces/silberschatz2001.trace --verbose
./pager --algo fifo --frames 3 --trace traces/belady.trace
./pager --algo nru --frames 3 --trace traces/escritas.trace --verbose
```

---

## 3. Executando a Simulação Visual Passo a Passo (Bônus)

1. Na raiz do projeto, inicie o servidor local:
   ```powershell
   # Windows
   python server.py

   # Linux / macOS
   python3 server.py
   ```
2. Abra no navegador o endereço exibido no terminal:
   ```text
   http://127.0.0.1:8000
   ```
3. **Como configurar e carregar um arquivo `.trace`:**
   - No painel superior, escolha qualquer um dos **7 algoritmos**, informe o **número de frames** (`N >= 1`) e clique em **Arquivo .trace → Escolher arquivo** para carregar qualquer traço da pasta `traces/` (`silberschatz2001.trace`, `belady.trace`, `escritas.trace`) ou um arquivo próprio.
   - Linhas em branco e comentários iniciados por `#` são automaticamente ignorados.
4. **Controles disponíveis na tela:**
   - **Avançar:** processa a próxima referência, destacando acertos (*hit*), faltas de página, página removida, escrita em disco (`M=1`) e o ponteiro do **Clock**.
   - **Voltar:** restaura exatamente o estado anterior (incluindo metadados dos frames, bits `R`/`M` e ponteiro do Clock).
   - **Executar tudo:** salta diretamente para o resumo ao final de todas as referências.
   - **Reproduzir / Pausar:** avança automaticamente a cada `x` segundos (aceita valores decimais com ponto ou vírgula, como `0.6` ou `0,6`), pausando automaticamente ao atingir o fim ou se o usuário clicar em *Avançar*/*Voltar*.
   - **Reiniciar:** retorna ao estado inicial anterior à primeira referência (`Passo 0 de N`).
