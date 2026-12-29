# Adapted from SmartPhoneMini YouTubeServer (GPL-3.0)
"""Helpers for YTMusicServer: text cleanup, FFmpeg lookup, LAN IP detection, and lyrics."""
import json
import os
import re
import shutil
import socket
import subprocess
import unicodedata
import urllib.error
import urllib.parse
import urllib.request

USER_AGENT = "YTMusicServer/1.0 (Termux; +https://github.com/khaidz120)"


def find_ffmpeg():
    p = shutil.which("ffmpeg")
    if p:
        return p
    for cand in (
        "/data/data/com.termux/files/usr/bin/ffmpeg",
        "/usr/bin/ffmpeg",
        "/usr/local/bin/ffmpeg",
    ):
        if os.path.isfile(cand) and os.access(cand, os.X_OK):
            return cand
    base = os.path.join(os.environ.get("LOCALAPPDATA", ""), "Microsoft", "WinGet", "Packages")
    if os.path.isdir(base):
        for root, _dirs, files in os.walk(base):
            if "ffmpeg.exe" in files:
                return os.path.join(root, "ffmpeg.exe")
    return None


def find_cloudflared():
    p = shutil.which("cloudflared")
    if p:
        return p
    for cand in (
        "/data/data/com.termux/files/usr/bin/cloudflared",
        "/usr/local/bin/cloudflared",
        "/usr/bin/cloudflared",
    ):
        if os.path.isfile(cand) and os.access(cand, os.X_OK):
            return cand
    return None


def clean_text(s):
    """Normalize Unicode NFC and keep readable ASCII/Latin/Vietnamese text."""
    s = unicodedata.normalize("NFC", s or "")
    out = []
    for c in s:
        o = ord(c)
        if o < 0x20 or o == 0x7F:
            out.append(" ")
        else:
            out.append(c)
    res = "".join(out)
    res = (
        res.replace("\u2013", "-")
        .replace("\u2014", "-")
        .replace("\u2018", "'")
        .replace("\u2019", "'")
        .replace("\u201c", '"')
        .replace("\u201d", '"')
        .replace("\u2026", "...")
    )
    return " ".join(res.split())


_NOISE_RE = re.compile(
    r"\s*[\(\[]\s*(?:official\s*(?:music\s*)?(?:video|audio|mv|lyric(?:s)?(?:\s*video)?|visualizer)|"
    r"lyrics?(?:\s*video)?|mv\s*official|audio|hd|4k|hq|vietsub|engsub|karaoke|"
    r"prod\.?\s*by[^\)\]]*|feat\.?[^\)\]]*|ft\.?[^\)\]]*)\s*[\)\]]",
    re.IGNORECASE,
)


def strip_title_noise(title):
    t = clean_text(title)
    t = _NOISE_RE.sub("", t)
    t = re.sub(r"\s{2,}", " ", t).strip(" -|")
    return t or clean_text(title)


def guess_artist_title(title, fallback_artist=""):
    """Split 'Artist - Title' if present and clean noise for better lyric matching."""
    cleaned = strip_title_noise(title)
    fb = clean_text(fallback_artist)
    fb = re.sub(r"\s*-\s*Topic$", "", fb, flags=re.IGNORECASE).strip()
    fb = re.sub(r"\s*VEVO$", "", fb, flags=re.IGNORECASE).strip()
    fb = re.sub(r"\s*Official$", "", fb, flags=re.IGNORECASE).strip()
    if " - " in cleaned:
        parts = cleaned.split(" - ", 1)
        left, right = parts[0].strip(), parts[1].strip()
        if left and right:
            return left, right
    return fb, cleaned


def safe_filename(name, ext=".mp3"):
    s = clean_text(name)
    s = re.sub(r'[\\/:*?"<>|]+', "-", s)
    s = s.strip(" .")
    if not s:
        s = "track"
    max_len = max(10, 96 - len(ext))
    s = s[:max_len].strip(" .")
    return f"{s}{ext}"


def _iface_ipv4_list():
    """Return [(iface, ip)] from `ip -4 -o addr show`, ignoring loopback/tunnel/VPN."""
    ip_bin = shutil.which("ip")
    if not ip_bin:
        return []
    try:
        out = subprocess.check_output([ip_bin, "-4", "-o", "addr", "show"], text=True, timeout=4)
    except Exception:
        return []
    rows = []
    skip_prefix = ("lo", "tun", "ppp", "rmnet", "dummy", "docker", "br-", "virbr")
    for line in out.splitlines():
        m = re.match(r"\d+:\s+([^\s@]+)(?:@[^\s]+)?\s+inet\s+(\d+\.\d+\.\d+\.\d+)/", line)
        if not m:
            continue
        iface, ip = m.group(1), m.group(2)
        if ip.startswith("127.") or iface.startswith(skip_prefix):
            continue
        rows.append((iface, ip))
    return rows


def local_ip():
    rows = _iface_ipv4_list()
    # Prefer the real Wi-Fi / LAN interface so a VPN/tun address (10.x) never
    # leaks into server_info.txt and breaks ESP32 local discovery.
    for prefix in ("wlan", "wifi", "eth", "en", "ap"):
        for iface, ip in rows:
            if iface.startswith(prefix):
                return ip
    if rows:
        return rows[0][1]
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        s.connect(("8.8.8.8", 80))
        ip = s.getsockname()[0]
        return "127.0.0.1" if ip.startswith(("127.", "10.9.")) else ip
    except OSError:
        return "127.0.0.1"
    finally:
        s.close()


def all_local_ips():
    ips = []
    primary = local_ip()
    if primary and primary != "127.0.0.1":
        ips.append(primary)
    for _iface, ip in _iface_ipv4_list():
        if ip and not ip.startswith("127.") and ip not in ips:
            ips.append(ip)
    if not ips:
        ips.append("127.0.0.1")
    return ips


def http_get_json(url, timeout=8):
    req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    with urllib.request.urlopen(req, timeout=timeout) as resp:
        raw = resp.read().decode("utf-8", "replace")
    return json.loads(raw)


def _ms_to_lrc(ms):
    ms = max(0, int(ms))
    mins = ms // 60000
    secs = (ms % 60000) // 1000
    cs = (ms % 1000) // 10
    return f"[{mins:02d}:{secs:02d}.{cs:02d}]"


def _fetch_lrclib(title, artist, duration=0):
    if not title:
        return None
    params = {"track_name": title}
    if artist:
        params["artist_name"] = artist
    if duration and duration > 0:
        params["duration"] = str(int(round(duration)))
    try:
        data = http_get_json("https://lrclib.net/api/get?" + urllib.parse.urlencode(params), timeout=8)
        if isinstance(data, dict):
            synced = (data.get("syncedLyrics") or "").strip()
            plain = (data.get("plainLyrics") or "").strip()
            if synced or plain:
                return {"ok": True, "source": "lrclib", "synced": bool(synced), "lrc": synced, "plain": plain}
    except Exception:
        pass

    # Fallback: /api/search
    try:
        sp = {"track_name": title}
        if artist:
            sp["artist_name"] = artist
        items = http_get_json("https://lrclib.net/api/search?" + urllib.parse.urlencode(sp), timeout=8)
        if isinstance(items, list) and items:
            # Prefer syncedLyrics with closest duration
            def score(it):
                has_sync = 0 if (it.get("syncedLyrics") or "").strip() else 1
                diff = abs((it.get("duration") or 0) - duration) if duration else 0
                return (has_sync, diff)

            items.sort(key=score)
            for it in items:
                synced = (it.get("syncedLyrics") or "").strip()
                plain = (it.get("plainLyrics") or "").strip()
                if synced or plain:
                    return {"ok": True, "source": "lrclib-search", "synced": bool(synced), "lrc": synced, "plain": plain}
    except Exception:
        pass

    # Fallback 2: generic q= search
    try:
        q = f"{artist} {title}".strip() if artist else title
        items = http_get_json("https://lrclib.net/api/search?" + urllib.parse.urlencode({"q": q}), timeout=8)
        if isinstance(items, list):
            for it in items:
                synced = (it.get("syncedLyrics") or "").strip()
                if synced:
                    return {"ok": True, "source": "lrclib-q", "synced": True, "lrc": synced, "plain": (it.get("plainLyrics") or "").strip()}
            for it in items:
                plain = (it.get("plainLyrics") or "").strip()
                if plain:
                    return {"ok": True, "source": "lrclib-q", "synced": False, "lrc": "", "plain": plain}
    except Exception:
        pass
    return None


def _fetch_ytmusic_lyrics(ytm, vid):
    if not ytm or not vid:
        return None
    try:
        watch = ytm.get_watch_playlist(videoId=vid)
        browse_id = watch.get("lyrics")
        if not browse_id:
            return None
        lyr = ytm.get_lyrics(browse_id)
        if not isinstance(lyr, dict):
            return None
        text = lyr.get("lyrics")
        if isinstance(text, str) and text.strip():
            return {"ok": True, "source": "ytmusic", "synced": False, "lrc": "", "plain": text.strip()}
        if isinstance(text, list):
            lines = []
            has_ts = False
            for row in text:
                if hasattr(row, "text"):
                    txt = (row.text or "").strip()
                    st = getattr(row, "start_time", None)
                elif isinstance(row, dict):
                    txt = (row.get("text") or "").strip()
                    st = row.get("start_time")
                else:
                    continue
                if not txt:
                    continue
                if st is not None:
                    has_ts = True
                    lines.append(f"{_ms_to_lrc(st)}{txt}")
                else:
                    lines.append(txt)
            if lines:
                body = "\n".join(lines)
                return {
                    "ok": True,
                    "source": "ytmusic-synced" if has_ts else "ytmusic",
                    "synced": has_ts,
                    "lrc": body if has_ts else "",
                    "plain": "\n".join(re.sub(r"^\[\d{2}:\d{2}\.\d{2}\]", "", ln) for ln in lines),
                }
    except Exception:
        pass
    return None


def _json3_to_lrc(data):
    lines = []
    for ev in data.get("events") or []:
        t_ms = ev.get("tStartMs")
        segs = ev.get("segs") or []
        text = "".join(s.get("utf8", "") for s in segs).replace("\n", " ").strip()
        if t_ms is None or not text:
            continue
        lines.append(f"{_ms_to_lrc(t_ms)}{text}")
    return "\n".join(lines)


def _fetch_yt_subtitles(vid, ytdlp_mod):
    if not vid or not ytdlp_mod:
        return None
    try:
        opts = {
            "quiet": True,
            "no_warnings": True,
            "skip_download": True,
        }
        with ytdlp_mod.YoutubeDL(opts) as ydl:
            info = ydl.extract_info(f"https://www.youtube.com/watch?v={vid}", download=False)
        subs = info.get("subtitles") or {}
        auto = info.get("automatic_captions") or {}
        for pool, src_name in ((subs, "yt-subs"), (auto, "yt-auto-subs")):
            for lang in ("vi", "en", "en-orig", "ja", "ko"):
                tracks = pool.get(lang)
                if not tracks:
                    continue
                for tr in tracks:
                    if tr.get("ext") == "json3" and tr.get("url"):
                        data = http_get_json(tr["url"], timeout=8)
                        lrc = _json3_to_lrc(data)
                        if lrc:
                            plain = "\n".join(re.sub(r"^\[\d{2}:\d{2}\.\d{2}\]", "", ln) for ln in lrc.splitlines())
                            return {"ok": True, "source": f"{src_name}:{lang}", "synced": True, "lrc": lrc, "plain": plain}
    except Exception:
        pass
    return None


def fetch_lyrics(vid, title, artist="", duration=0, ytm=None, ytdlp_mod=None):
    """Fetch synced LRC or plain lyrics from LRCLIB -> YT Music -> YouTube captions."""
    g_artist, g_title = guess_artist_title(title, artist)
    res = _fetch_lrclib(g_title, g_artist, duration)
    if res and res.get("synced"):
        return res
    best_plain = res

    ytm_res = _fetch_ytmusic_lyrics(ytm, vid)
    if ytm_res and ytm_res.get("synced"):
        return ytm_res
    if ytm_res and not best_plain:
        best_plain = ytm_res

    # Try original title without guessing split if artist was different
    raw_title = strip_title_noise(title)
    if raw_title != g_title:
        alt = _fetch_lrclib(raw_title, artist, duration)
        if alt and alt.get("synced"):
            return alt
        if alt and not best_plain:
            best_plain = alt

    if best_plain:
        return best_plain

    sub_res = _fetch_yt_subtitles(vid, ytdlp_mod)
    if sub_res:
        return sub_res

    return {"ok": False, "source": "none", "synced": False, "lrc": "", "plain": ""}
