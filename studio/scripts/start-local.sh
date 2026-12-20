#!/usr/bin/env bash
# Start the loopback-only Studio workbench. Requires CMake, uv and Node.js 24.
set -euo pipefail
cd "$(dirname "$0")/../.."
if ! command -v cmake >/dev/null && [[ -x .venv/bin/cmake ]]; then
  export PATH="$PWD/.venv/bin:$PATH"
fi
export UV_CACHE_DIR="${UV_CACHE_DIR:-$PWD/build/studio-uv-cache}"
export npm_config_cache="${npm_config_cache:-$PWD/build/studio-npm-cache}"
cmake --preset bootstrap
cmake --build --preset bootstrap --target uim_worker --parallel 2
uv sync --project studio/backend --frozen --no-dev --inexact
cd studio/frontend
if [[ ! -x node_modules/.bin/vite ]] || ! cmp -s package-lock.json node_modules/.studio-installed; then
  npm ci --no-audit --no-fund
  cp package-lock.json node_modules/.studio-installed
fi

backend=
frontend=
cleanup() {
  trap - EXIT INT TERM
  if [[ -n "$frontend" ]]; then kill "$frontend" 2>/dev/null || true; fi
  if [[ -n "$backend" ]]; then kill "$backend" 2>/dev/null || true; fi
  wait || true
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

../backend/.venv/bin/python -m uvicorn server:app --app-dir ../backend --host 127.0.0.1 --port 8000 &
backend=$!
for attempt in {1..100}; do
  kill -0 "$backend"
  if curl -fs --max-time 1 http://127.0.0.1:8000/api/state >/dev/null; then break; fi
  if [[ "$attempt" == 100 ]]; then echo 'Backend startup timed out' >&2; exit 1; fi
  sleep .1
done
node node_modules/vite/bin/vite.js --host 127.0.0.1 --port 5173 --strictPort &
frontend=$!
wait -n "$backend" "$frontend"
