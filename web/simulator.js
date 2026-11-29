function parseTrace(texto) {
  const refs = [];
  const linhas = texto.split(/\r?\n/);

  for (const bruta of linhas) {
    const linha = bruta.trim();
    if (!linha || linha.startsWith("#")) continue;

    const partes = linha.split(/\s+/);
    const page = parseInt(partes[0], 10);
    if (isNaN(page)) continue;

    const modo = (partes[1] || "R").toUpperCase();
    refs.push({ page, is_write: modo === "W" });
  }
  return refs;
}

function escolherVitima(algo, frames, refs, idxAtual, estadoClock) {
  const n = frames.length;

  if (algo === "clock") {
    while (frames[estadoClock.ponteiro].bit_r === 1) {
      frames[estadoClock.ponteiro].bit_r = 0;
      estadoClock.ponteiro = (estadoClock.ponteiro + 1) % n;
    }
    const vitima = estadoClock.ponteiro;
    estadoClock.ponteiro = (estadoClock.ponteiro + 1) % n;
    return vitima;
  }

  if (algo === "opt") {
    let escolhido = 0;
    let maisDistante = -1;

    for (let i = 0; i < n; i++) {
      let proximoUso = refs.length;
      for (let j = idxAtual + 1; j < refs.length; j++) {
        if (refs[j].page === frames[i].page_id) {
          proximoUso = j;
          break;
        }
      }
      if (i === 0 || proximoUso > maisDistante ||
         (proximoUso === maisDistante && frames[i].loaded_at < frames[escolhido].loaded_at)) {
        escolhido = i;
        maisDistante = proximoUso;
      }
    }
    return escolhido;
  }

  let escolhido = 0;
  for (let i = 1; i < n; i++) {
    const atual = frames[i];
    const melhor = frames[escolhido];
    let trocar = false;

    if (algo === "fifo") {
      trocar = atual.loaded_at < melhor.loaded_at;
    } else if (algo === "lru") {
      trocar = atual.last_used < melhor.last_used ||
               (atual.last_used === melhor.last_used && atual.loaded_at < melhor.loaded_at);
    } else if (algo === "nru") {
      const classeAtual = 2 * atual.bit_r + atual.bit_m;
      const classeMelhor = 2 * melhor.bit_r + melhor.bit_m;
      trocar = classeAtual < classeMelhor ||
               (classeAtual === classeMelhor && atual.loaded_at < melhor.loaded_at);
    } else if (algo === "lfu") {
      trocar = atual.freq < melhor.freq ||
               (atual.freq === melhor.freq && atual.loaded_at < melhor.loaded_at);
    } else if (algo === "mfu") {
      trocar = atual.freq > melhor.freq ||
               (atual.freq === melhor.freq && atual.loaded_at < melhor.loaded_at);
    }

    if (trocar) escolhido = i;
  }

  return escolhido;
}

function simulateLocally(traceText, algo, numFrames) {
  const refs = parseTrace(traceText);
  const frames = Array.from({ length: numFrames }, () => ({
    page_id: -1, loaded_at: -1, last_used: -1, freq: 0, bit_r: 0, bit_m: 0
  }));

  const estadoClock = { ponteiro: 0 };
  let faltas = 0;
  let eviccoes = 0;
  let escritas = 0;

  const historico = [{
    step: 0, page: -1, is_write: false, hit: false, evicted: false,
    evicted_page: -1, target_frame: -1, disk_write: false,
    clock_hand: 0, faults_so_far: 0, evictions_so_far: 0, writes_so_far: 0,
    frames: frames.map(f => ({ ...f }))
  }];

  refs.forEach((ref, idx) => {
    const passo = idx + 1;
    let alvo = frames.findIndex(f => f.page_id === ref.page);
    const acerto = alvo !== -1;
    let removeu = false;
    let paginaRemovida = -1;
    let escreveuDisco = false;

    if (acerto) {
      frames[alvo].last_used = passo;
      frames[alvo].freq += 1;
      frames[alvo].bit_r = 1;
      if (ref.is_write) frames[alvo].bit_m = 1;
    } else {
      faltas++;
      const livre = frames.findIndex(f => f.page_id === -1);

      if (livre !== -1) {
        alvo = livre;
      } else {
        eviccoes++;
        removeu = true;
        alvo = escolherVitima(algo, frames, refs, idx, estadoClock);
        paginaRemovida = frames[alvo].page_id;

        if (frames[alvo].bit_m === 1) {
          escreveuDisco = true;
          escritas++;
        }
      }

      frames[alvo] = {
        page_id: ref.page,
        loaded_at: passo,
        last_used: passo,
        freq: 1,
        bit_r: 1,
        bit_m: ref.is_write ? 1 : 0
      };
    }

    if (algo === "nru" && passo % 4 === 0) {
      frames.forEach(f => {
        if (f.page_id !== -1) f.bit_r = 0;
      });
    }

    historico.push({
      step: passo,
      page: ref.page,
      is_write: ref.is_write,
      hit: acerto,
      evicted: removeu,
      evicted_page: paginaRemovida,
      target_frame: alvo,
      disk_write: escreveuDisco,
      clock_hand: estadoClock.ponteiro,
      faults_so_far: faltas,
      evictions_so_far: eviccoes,
      writes_so_far: escritas,
      frames: frames.map(f => ({ ...f }))
    });
  });

  return historico;
}
