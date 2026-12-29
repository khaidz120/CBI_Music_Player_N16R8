#!/data/data/com.termux/files/usr/bin/bash
set -e

DIR="$(cd "$(dirname "$0")" && pwd)"
cd "$DIR"

PORT="${PORT:-8765}"
UDP_PORT="${UDP_PORT:-8766}"
HOST="${HOST:-0.0.0.0}"

if ! command -v python3 >/dev/null 2>&1; then
  echo "[!] Chua co python3. Chay: pkg install python"
  exit 1
fi
if ! command -v ffmpeg >/dev/null 2>&1; then
  echo "[!] Canh bao: chua co ffmpeg. Hay cai: pkg install ffmpeg"
fi

# Giu CPU khong bi Termux sleep (neu co termux-wake-lock)
if command -v termux-wake-lock >/dev/null 2>&1; then
  termux-wake-lock || true
fi

exec python3 "$DIR/server.py" --host "$HOST" --port "$PORT" --udp-port "$UDP_PORT" "$@"
