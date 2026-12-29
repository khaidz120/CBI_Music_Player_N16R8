#!/data/data/com.termux/files/usr/bin/bash
set -e

PORT="${PORT:-8765}"
if ! command -v cloudflared >/dev/null 2>&1; then
  echo "[!] Chua co cloudflared. Cai tren Termux bang:"
  echo "    pkg install cloudflared"
  exit 1
fi

echo "Dang mo Cloudflare Quick Tunnel toi http://127.0.0.1:${PORT} ..."
echo "Lay link https://*.trycloudflare.com ben duoi de truy cap tu ngoai mang."
exec cloudflared tunnel --no-autoupdate --url "http://127.0.0.1:${PORT}"
