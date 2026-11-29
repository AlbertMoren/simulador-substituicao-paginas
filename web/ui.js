function renderizarTela(steps, passoAtual, algo, aoClicarPasso) {
  if (!steps.length) return;

  const snap = steps[passoAtual];
  const totalRefs = steps.length - 1;

  document.getElementById("stepCounter").textContent = `${passoAtual} de ${totalRefs}`;

  const badge = document.getElementById("resultBadge");
  const detail = document.getElementById("eventDetail");

  if (passoAtual === 0) {
    document.getElementById("currentRef").textContent = "-";
    badge.className = "badge neutral";
    badge.textContent = "Estado inicial";
    detail.textContent = "Todos os frames iniciam vazios.";
  } else {
    const tipoAcesso = snap.is_write ? "W (escrita)" : "R (leitura)";
    document.getElementById("currentRef").textContent = `página ${snap.page} [${tipoAcesso}]`;

    if (snap.hit) {
      badge.className = "badge hit";
      badge.textContent = "ACERTO (Hit)";
      detail.textContent = `A página ${snap.page} já estava residente no Frame ${snap.target_frame}.`;
    } else {
      badge.className = "badge fault";
      badge.textContent = "FALTA DE PÁGINA";
      if (snap.evicted) {
        const msgDisco = snap.disk_write ? " | Escrita em disco (M=1)" : " | Sem escrita em disco (M=0)";
        detail.textContent = `Entrou página ${snap.page} no Frame ${snap.target_frame} | Saiu página ${snap.evicted_page}${msgDisco}.`;
      } else {
        detail.textContent = `Entrou página ${snap.page} no Frame livre ${snap.target_frame} (sem remoção).`;
      }
    }
  }

  const framesGrid = document.getElementById("framesGrid");
  framesGrid.innerHTML = "";

  snap.frames.forEach((f, idx) => {
    const box = document.createElement("div");
    box.className = "frame-box";

    if (f.page_id === -1) {
      box.classList.add("free");
    } else if (passoAtual > 0 && idx === snap.target_frame) {
      box.classList.add(snap.hit ? "target-hit" : "target-fault");
    }

    const marcaClock = (algo === "clock" && idx === snap.clock_hand)
      ? `<span class="clock-tag">▲ ptr</span>`
      : `<span></span>`;

    if (f.page_id === -1) {
      box.innerHTML = `
        <div class="frame-header"><span>Frame ${idx}</span>${marcaClock}</div>
        <div class="frame-page">.</div>
        <div class="frame-meta">Livre</div>
      `;
    } else {
      box.innerHTML = `
        <div class="frame-header"><span>Frame ${idx}</span>${marcaClock}</div>
        <div class="frame-page">Pág ${f.page_id}</div>
        <div class="frame-meta">
          entrada: #${f.loaded_at} | últ: #${f.last_used}<br>
          freq: ${f.freq} | R=${f.bit_r} | M=${f.bit_m}
        </div>
      `;
    }
    framesGrid.appendChild(box);
  });

  const strip = document.getElementById("traceStrip");
  strip.innerHTML = "";
  for (let i = 1; i < steps.length; i++) {
    const s = steps[i];
    const chip = document.createElement("span");
    chip.className = "ref-chip";
    if (i <= passoAtual) chip.classList.add(s.hit ? "done-hit" : "done-fault");
    if (i === passoAtual) chip.classList.add("active");
    chip.textContent = s.is_write ? `${s.page}W` : `${s.page}`;
    chip.title = `Ir para passo ${i}`;
    chip.addEventListener("click", () => aoClicarPasso(i));
    strip.appendChild(chip);
  }

  const taxa = passoAtual > 0 ? ((snap.faults_so_far / passoAtual) * 100).toFixed(2) : "0.00";
  document.getElementById("stRefs").textContent = `${passoAtual}`;
  document.getElementById("stFaults").textContent = `${snap.faults_so_far}`;
  document.getElementById("stRate").textContent = `${taxa}%`;
  document.getElementById("stEvictions").textContent = `${snap.evictions_so_far}`;
  document.getElementById("stWrites").textContent = `${snap.writes_so_far}`;
}
