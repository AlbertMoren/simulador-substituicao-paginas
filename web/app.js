const TRACO_PADRAO = "7\n0\n1\n2\n0\n3\n0\n4\n2\n3\n0\n3\n2\n1\n2\n0\n1\n7\n0\n1";

let textoTraco = TRACO_PADRAO;
let nomeTraco = "silberschatz2001.trace";
let steps = [];
let passoAtual = 0;
let timerId = null;

const algoSelect = document.getElementById("algoSelect");
const framesInput = document.getElementById("framesInput");
const traceFile = document.getElementById("traceFile");
const btnRunConfig = document.getElementById("btnRunConfig");
const sourceInfo = document.getElementById("sourceInfo");

const btnReset = document.getElementById("btnReset");
const btnPrev = document.getElementById("btnPrev");
const btnNext = document.getElementById("btnNext");
const btnEnd = document.getElementById("btnEnd");
const btnPlay = document.getElementById("btnPlay");
const btnPause = document.getElementById("btnPause");
const intervalInput = document.getElementById("intervalInput");

function atualizarTela() {
  const totalRefs = Math.max(0, steps.length - 1);
  btnReset.disabled = passoAtual === 0;
  btnPrev.disabled = passoAtual === 0;
  btnNext.disabled = passoAtual >= totalRefs;
  btnEnd.disabled = passoAtual >= totalRefs;
  if (timerId === null) btnPlay.disabled = passoAtual >= totalRefs;

  renderizarTela(steps, passoAtual, algoSelect.value, (indiceEscolhido) => {
    pararAutoPlay();
    passoAtual = indiceEscolhido;
    atualizarTela();
  });
}

function obterIntervaloMs() {
  const texto = String(intervalInput.value || "0.6").trim().replace(",", ".");
  const seg = parseFloat(texto);
  if (isNaN(seg) || seg <= 0) return 600;
  return Math.max(100, seg * 1000);
}

function pararAutoPlay() {
  if (timerId !== null) {
    clearInterval(timerId);
    timerId = null;
  }
  btnPlay.disabled = passoAtual >= steps.length - 1;
  btnPause.disabled = true;
}

function iniciarAutoPlay() {
  if (passoAtual >= steps.length - 1) return;
  pararAutoPlay();
  btnPlay.disabled = true;
  btnPause.disabled = false;

  timerId = setInterval(() => {
    if (passoAtual < steps.length - 1) {
      passoAtual++;
      atualizarTela();
      if (passoAtual >= steps.length - 1) pararAutoPlay();
    } else {
      pararAutoPlay();
    }
  }, obterIntervaloMs());
}

async function rodarSimulacao() {
  pararAutoPlay();
  const algo = algoSelect.value;
  const numFrames = Math.max(1, parseInt(framesInput.value, 10) || 3);
  framesInput.value = numFrames;

  try {
    const resp = await fetch("/simulate", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ algo, frames: numFrames, trace: textoTraco })
    });
    if (!resp.ok) throw new Error("sem servidor");
    const data = await resp.json();
    const carregados = Array.isArray(data) ? data : data.steps;
    if (!Array.isArray(carregados) || carregados.length === 0) throw new Error("vazio");
    steps = carregados;
    sourceInfo.textContent = `Traço: ${nomeTraco} (via servidor C++)`;
  } catch (_) {
    steps = simulateLocally(textoTraco, algo, numFrames);
    sourceInfo.textContent = `Traço: ${nomeTraco}`;
  }

  passoAtual = 0;
  atualizarTela();
}

btnNext.addEventListener("click", () => {
  pararAutoPlay();
  if (passoAtual < steps.length - 1) {
    passoAtual++;
    atualizarTela();
  }
});

btnPrev.addEventListener("click", () => {
  pararAutoPlay();
  if (passoAtual > 0) {
    passoAtual--;
    atualizarTela();
  }
});

btnReset.addEventListener("click", () => {
  pararAutoPlay();
  passoAtual = 0;
  atualizarTela();
});

btnEnd.addEventListener("click", () => {
  pararAutoPlay();
  passoAtual = steps.length - 1;
  atualizarTela();
});

btnPlay.addEventListener("click", iniciarAutoPlay);
btnPause.addEventListener("click", pararAutoPlay);

intervalInput.addEventListener("change", () => {
  if (timerId !== null) iniciarAutoPlay();
});

algoSelect.addEventListener("change", rodarSimulacao);
btnRunConfig.addEventListener("click", rodarSimulacao);

traceFile.addEventListener("change", async (ev) => {
  const file = ev.target.files[0];
  if (!file) return;
  textoTraco = await file.text();
  nomeTraco = file.name;
  rodarSimulacao();
});

rodarSimulacao();
