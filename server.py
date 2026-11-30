# Servidor local que entrega a pasta web/ e roda o executável C++ no endpoint POST /simulate

from __future__ import annotations

import argparse
from http import HTTPStatus
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import threading

PROJECT_ROOT = Path(__file__).resolve().parent
WEB_DIR = PROJECT_ROOT / "web"
SRC_DIR = PROJECT_ROOT / "src"
BINARY_NAME = "pager.exe" if os.name == "nt" else "pager"
BINARY_PATH = PROJECT_ROOT / BINARY_NAME

VALID_ALGOS = {"fifo", "lru", "opt", "clock", "nru", "lfu", "mfu"}
MAX_FRAMES = 100000
BUILD_LOCK = threading.Lock()


def find_gpp_compiler() -> str | None:
    # Procura g++, clang++ ou c++ no PATH (Linux, macOS e Windows) ou WinLibs no Windows
    for compiler_name in ("g++", "clang++", "c++"):
        in_path = shutil.which(compiler_name)
        if in_path:
            return in_path

    if os.name == "nt":
        local_app_data = Path(os.environ.get("LOCALAPPDATA", ""))
        packages_dir = local_app_data / "Microsoft" / "WinGet" / "Packages"
        if packages_dir.is_dir():
            for candidate in packages_dir.rglob("g++.exe"):
                return str(candidate)

    return None


def ensure_pager_binary() -> Path:
    # Recompila o executável C++ caso ainda não exista ou algum arquivo em src/ tenha mudado
    with BUILD_LOCK:
        sources = sorted(SRC_DIR.glob("*.cpp"))
        headers = sorted(SRC_DIR.glob("*.hpp"))
        latest_mtime = max((p.stat().st_mtime for p in [*sources, *headers]), default=0.0)

        if BINARY_PATH.is_file() and BINARY_PATH.stat().st_mtime >= latest_mtime:
            return BINARY_PATH

        compiler = find_gpp_compiler()
        if not compiler:
            raise RuntimeError(
                "Compilador g++ não encontrado. Compile manualmente `src/*.cpp` gerando "
                f"`{BINARY_NAME}` na raiz do projeto."
            )

        cmd = [
            compiler,
            "-std=c++17",
            "-O2",
            "-Wall",
            "-Wextra",
            *[str(s) for s in sources],
            "-o",
            str(BINARY_PATH),
        ]
        print(f"[build] Compilando simulador: {' '.join(cmd)}")
        proc = subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8", errors="replace")
        if proc.returncode != 0:
            raise RuntimeError(f"Erro ao compilar o simulador:\n{proc.stderr}")

        return BINARY_PATH


def run_simulation(algo: str, num_frames: int, trace_content: str, binary: Path) -> bytes:
    # Salva a cadeia de referências num arquivo temporário e chama `pager --json`
    algo_norm = algo.strip().lower()
    if algo_norm not in VALID_ALGOS:
        raise ValueError(f"Algoritmo inválido: '{algo}'.")
    if num_frames < 1 or num_frames > MAX_FRAMES:
        raise ValueError(f"O número de frames deve estar entre 1 e {MAX_FRAMES}.")

    with tempfile.NamedTemporaryFile(
        mode="w", suffix=".trace", encoding="utf-8", delete=False
    ) as tmp:
        tmp.write(trace_content)
        tmp_path = Path(tmp.name)

    try:
        proc = subprocess.run(
            [
                str(binary),
                "--algo",
                algo_norm,
                "--frames",
                str(num_frames),
                "--trace",
                str(tmp_path),
                "--json",
            ],
            capture_output=True,
            check=False,
        )
        if proc.returncode != 0:
            stderr_msg = proc.stderr.decode("utf-8", errors="replace").strip()
            raise ValueError(stderr_msg or f"Simulador retornou código {proc.returncode}")

        json.loads(proc.stdout.decode("utf-8"))
        return proc.stdout
    finally:
        tmp_path.unlink(missing_ok=True)


class PagerRequestHandler(SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs) -> None:
        super().__init__(*args, directory=str(WEB_DIR), **kwargs)

    def do_POST(self) -> None:  # noqa: N802
        if self.path.split("?", 1)[0] != "/simulate":
            self._send_json_error(HTTPStatus.NOT_FOUND, "Rota não encontrada.")
            return

        content_length = int(self.headers.get("Content-Length", "0"))
        raw_body = self.rfile.read(content_length)

        try:
            body = json.loads(raw_body.decode("utf-8", errors="replace"))
            if not isinstance(body, dict):
                raise ValueError("O corpo da requisição deve ser um objeto JSON.")

            algo = str(body.get("algo", "lru"))
            raw_frames = body.get("frames", 3)
            if isinstance(raw_frames, bool):
                raise ValueError("Número de frames inválido.")
            num_frames = int(raw_frames)
            trace_text = str(body.get("trace", ""))

            binary = ensure_pager_binary()
            payload = run_simulation(algo, num_frames, trace_text, binary)
        except (ValueError, TypeError) as exc:
            self._send_json_error(HTTPStatus.BAD_REQUEST, str(exc))
            return
        except Exception as exc:  # noqa: BLE001
            self._send_json_error(HTTPStatus.INTERNAL_SERVER_ERROR, str(exc))
            return

        self.send_response(HTTPStatus.OK)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(payload)))
        self.end_headers()
        self.wfile.write(payload)

    def _send_json_error(self, status: HTTPStatus, message: str) -> None:
        data = json.dumps({"error": message}, ensure_ascii=False).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Servidor local do Simulador de Substituição de Páginas."
    )
    parser.add_argument("--host", default="127.0.0.1", help="Host (padrão: 127.0.0.1).")
    parser.add_argument("--port", type=int, default=8000, help="Porta (padrão: 8000).")
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    if not WEB_DIR.is_dir():
        print(f"Erro: pasta web não encontrada em {WEB_DIR}", file=sys.stderr)
        return 1

    try:
        ensure_pager_binary()
    except RuntimeError as exc:
        print(f"Aviso: {exc}", file=sys.stderr)

    server = ThreadingHTTPServer((args.host, args.port), PagerRequestHandler)
    print(f"Simulador Visual rodando em: http://{args.host}:{args.port}")
    print("Pressione Ctrl+C para encerrar.")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nServidor encerrado.")
    finally:
        server.server_close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
