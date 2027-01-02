#!/usr/bin/env python3
# Adapted from SmartPhoneMini YouTubeServer (GPL-3.0)
"""YouTube Music Server for Termux (Android), browsers, and ESP32-S3 music players.

Endpoints:
  GET /                              -> Built-in mobile-friendly Web UI
  GET /api/status                    -> Server status, local IP, port, Cloudflare URL
  GET /api/feed?tab=trending|vpop|usuk|lofi|ballad|remix
  GET /api/search?q=...&limit=20     -> JSON list of tracks (YT Music / yt-dlp)
  GET /api/track/<id>                -> Track metadata & media URLs
  GET /cover/<id>.jpg?size=300       -> Baseline JPEG cover art (square crop)
  GET /api/lyrics/<id>               -> JSON lyrics (LRCLIB / YT Music / YT captions)
  GET /lyrics/<id>.lrc               -> UTF-8 .lrc lyrics file
  GET /stream/<id>.mp3?t=0&br=128    -> Live MP3 stream (ffmpeg)
  GET /download/<id>.mp3?br=128      -> MP3 file download with Content-Length
  GET /api/audio_url/<id>            -> Direct upstream audio URL (JSON)

UDP discovery (port 8766):
  Send "YTSRV?" or "YTMUSRV?" -> replies "YTMUSRV <port>"
"""
import argparse
import json
import os
import re
import select
import signal
import socket
import subprocess
import sys
import tempfile
import threading
import time
import urllib.parse
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

import ytmusic_helpers as h

try:
    import requests
except ImportError:
    requests = None

try:
    import yt_dlp
except ImportError:
    yt_dlp = None

try:
    from ytmusicapi import YTMusic
    _YTM_AVAILABLE = True
except ImportError:
    YTMusic = None
    _YTM_AVAILABLE = False


class _TimeoutSession(requests.Session if requests else object):
    """Cap ytmusicapi network waits so a slow YouTube response falls back quickly."""
    def request(self, method, url, **kwargs):
        kwargs["timeout"] = (7, 12)
        return super().request(method, url, **kwargs)

VERSION = "1.4.4"
DEFAULT_HOST = os.environ.get("HOST", "0.0.0.0")
DEFAULT_PORT = int(os.environ.get("PORT", "8765"))
DEFAULT_UDP_PORT = int(os.environ.get("UDP_PORT", "8766"))
DEFAULT_BITRATE = int(os.environ.get("AUDIO_BITRATE", "128"))
ALLOWED_BITRATES = (64, 96, 128, 192, 256, 320)
LIST_N = 20
MAX_PAGE_LIMIT = 50
POOL_BATCH = 60
MAX_POOL = 100
POOL_TTL = 600
MAX_DOWNLOAD_BYTES = 24 * 1024 * 1024  # 24 MB cap for ESP32-friendly /download

TABS = {
    "trending": "nhạc trẻ thịnh hành việt nam",
    "vpop": "nhạc việt hay nhất",
    "usuk": "top us uk hits",
    "lofi": "lofi chill vietnamese",
    "ballad": "ballad việt buồn",
    "remix": "nhạc remix việt hay",
}
# Extra keyword appended to a free-text search when that category chip is active.
TAB_SEARCH_HINTS = {
    "trending": "",
    "vpop": "vpop",
    "usuk": "us-uk",
    "lofi": "lofi",
    "ballad": "ballad",
    "remix": "remix",
}

CLIENTS = [None, "android_vr", "tv_embedded", "ios", "web"]
VID_RE = re.compile(r"^[A-Za-z0-9_-]{6,20}$")
TRYCF_RE = re.compile(r"https://(?!api\.|www\.)[a-z0-9-]+\.trycloudflare\.com", re.IGNORECASE)

BASE_DIR = os.path.dirname(os.path.abspath(__file__))
INFO_FILE = os.path.join(BASE_DIR, "server_info.txt")
MP3_CACHE_DIR = os.path.join(tempfile.gettempdir(), "ytmusicserver_mp3_cache")
MAX_MP3_CACHE_BYTES = 128 * 1024 * 1024
MP3_PART_MAX_AGE = 15 * 60  # orphaned .part files older than this are removed
_download_lock = threading.Lock()
_stream_lock = threading.Lock()
_active_streams = {}  # client IP -> cancel event for its newest /stream request

FFMPEG = h.find_ffmpeg()
CLOUDFLARED = h.find_cloudflared()
YTM = None
if _YTM_AVAILABLE:
    try:
        YTM = YTMusic(requests_session=_TimeoutSession()) if requests else YTMusic()
    except Exception:
        YTM = None

_cache = {}
_cache_lock = threading.Lock()
_meta_cache = {}
_pool_cache = {}
_state = {
    "host": DEFAULT_HOST,
    "port": DEFAULT_PORT,
    "udp_port": DEFAULT_UDP_PORT,
    "local_ip": "127.0.0.1",
    "all_ips": ["127.0.0.1"],
    "public_url": "",
    "started_at": time.time(),
    "tunnel_proc": None,
}


def log(*args):
    print(time.strftime("%H:%M:%S"), *args, flush=True)


def cached(key, ttl, fn):
    now = time.time()
    with _cache_lock:
        hit = _cache.get(key)
        if hit and now - hit[0] < ttl:
            return hit[1]
    val = fn()
    with _cache_lock:
        if len(_cache) > 512:
            oldest_keys = sorted(_cache.keys(), key=lambda k: _cache[k][0])[:128]
            for k in oldest_keys:
                _cache.pop(k, None)
        _cache[key] = (now, val)
    return val


def remember_meta(item):
    vid = item.get("id")
    if vid:
        with _cache_lock:
            _meta_cache[vid] = item
            if len(_meta_cache) > 400:
                first_key = next(iter(_meta_cache))
                _meta_cache.pop(first_key, None)


def get_meta_cached(vid):
    with _cache_lock:
        return dict(_meta_cache.get(vid) or {})


def write_server_info():
    lines = [
        f"YTMusicServer v{VERSION}",
        f"Updated:    {time.strftime('%Y-%m-%d %H:%M:%S')}",
        f"Bind:       {_state['host']}:{_state['port']}",
        f"Local IP:   {_state['local_ip']}",
        f"All IPs:    {', '.join(_state['all_ips'])}",
        f"Port:       {_state['port']}",
        f"UDP Port:   {_state['udp_port']}",
        f"Local URL:  http://{_state['local_ip']}:{_state['port']}",
    ]
    if _state["public_url"]:
        lines.append(f"Public URL: {_state['public_url']} (Cloudflare Tunnel)")
    else:
        lines.append("Public URL: (chua bat Cloudflare Tunnel)")
    try:
        with open(INFO_FILE, "w", encoding="utf-8") as f:
            f.write("\n".join(lines) + "\n")
    except OSError as e:
        log("warn: cannot write server_info.txt:", e)


def valid_vid(vid):
    return bool(vid and VID_RE.match(vid))


def _parse_dur_str(s):
    if not s:
        return 0
    if isinstance(s, (int, float)):
        return int(s)
    parts = str(s).strip().split(":")
    try:
        nums = [int(p) for p in parts]
    except ValueError:
        return 0
    if len(nums) == 2:
        return nums[0] * 60 + nums[1]
    if len(nums) == 3:
        return nums[0] * 3600 + nums[1] * 60 + nums[2]
    return 0


def _best_thumb_url(thumbs, vid):
    if isinstance(thumbs, list) and thumbs:
        best = max(thumbs, key=lambda t: (t.get("width") or 0) * (t.get("height") or 0))
        if best.get("url"):
            return best["url"]
    return f"https://i.ytimg.com/vi/{vid}/hqdefault.jpg"


def _make_track_obj(vid, title, artist, album, dur, thumb_url="", source="yt"):
    clean_t = h.clean_text(title)[:150]
    clean_a = h.clean_text(artist)[:80]
    item = {
        "id": vid,
        "title": clean_t,
        "artist": clean_a,
        "album": h.clean_text(album)[:80],
        "dur": int(dur or 0),
        "thumb": thumb_url or f"https://i.ytimg.com/vi/{vid}/hqdefault.jpg",
        "coverUrl": f"/cover/{vid}.jpg?size=300",
        "streamUrl": f"/stream/{vid}.mp3",
        "downloadUrl": f"/download/{vid}.mp3",
        "lyricsUrl": f"/lyrics/{vid}.lrc",
        "source": source,
    }
    remember_meta(item)
    return item


def search_tracks(query, limit=LIST_N):
    limit = max(1, min(int(limit or LIST_N), MAX_POOL))
    seen = set()
    # 1. Try ytmusicapi first for clean music metadata (song, artist, album, square art)
    if YTM is not None:
        try:
            rows = YTM.search(query, filter="songs", limit=limit)
            out = []
            for e in rows or []:
                vid = e.get("videoId")
                if not valid_vid(vid) or vid in seen:
                    continue
                seen.add(vid)
                artists = ", ".join(a.get("name", "") for a in (e.get("artists") or []) if a.get("name"))
                album = (e.get("album") or {}).get("name", "") if isinstance(e.get("album"), dict) else ""
                dur = e.get("duration_seconds") or _parse_dur_str(e.get("duration"))
                thumb_url = _best_thumb_url(e.get("thumbnails"), vid)
                out.append(_make_track_obj(vid, e.get("title"), artists, album, dur, thumb_url, "ytmusic"))
                if len(out) >= limit:
                    break
            if out:
                return out
        except Exception as e:
            log("ytmusicapi search fallback:", e)

    # 2. Fallback to yt-dlp ytsearch
    if yt_dlp is None:
        raise RuntimeError("yt-dlp is not installed. Run: pip install yt-dlp")
    ytdlp_n = max(limit, min(limit * 2, 200))
    opts = {
        "quiet": True,
        "no_warnings": True,
        "extract_flat": "in_playlist",
        "skip_download": True,
        "playlistend": ytdlp_n,
        "socket_timeout": 10,
        "retries": 1,
        "extractor_retries": 0,
    }
    with yt_dlp.YoutubeDL(opts) as ydl:
        src = query if query.startswith("https://") else f"ytsearch{ytdlp_n}:{query}"
        info = ydl.extract_info(src, download=False)
    out = []
    for e in info.get("entries") or []:
        vid = e.get("id")
        dur = e.get("duration")
        if not valid_vid(vid) or not dur or vid in seen or e.get("live_status") in ("is_live", "is_upcoming"):
            continue
        seen.add(vid)
        raw_title = e.get("title") or ""
        raw_artist = e.get("channel") or e.get("uploader") or ""
        g_artist, g_title = h.guess_artist_title(raw_title, raw_artist)
        thumb_url = _best_thumb_url(e.get("thumbnails"), vid)
        out.append(_make_track_obj(vid, g_title, g_artist or raw_artist, "", dur, thumb_url, "youtube"))
        if len(out) >= limit:
            break
    return out


def get_search_pool(query, need):
    """Return (pool, complete) for query, fetching exactly what the page needs.

    Fetching a small limit (10/20) avoids ytmusicapi continuation requests on the
    first page, so search/feed responses stay fast. Larger pages are fetched on
    demand and merged into the cache instead of pre-fetching 60 tracks upfront.
    """
    now = time.time()
    key = str(query)
    need = max(1, min(int(need or LIST_N), MAX_POOL))
    with _cache_lock:
        hit = _pool_cache.get(key)
    if hit and now - hit[0] < POOL_TTL:
        items = hit[1]
        complete = hit[2]
        if len(items) >= need or complete:
            return items, complete
    else:
        items = []
        complete = False
    fetch_n = need
    fresh = search_tracks(query, fetch_n)
    if items and len(fresh) < len(items):
        merged = list(items)
        seen = {x.get("id") for x in merged}
        for x in fresh:
            if x.get("id") not in seen:
                merged.append(x)
                seen.add(x.get("id"))
        fresh = merged
    complete = len(fresh) < fetch_n or fetch_n >= MAX_POOL
    with _cache_lock:
        if len(_pool_cache) > 64:
            oldest = sorted(_pool_cache.keys(), key=lambda k: _pool_cache[k][0])[:16]
            for k in oldest:
                _pool_cache.pop(k, None)
        _pool_cache[key] = (now, fresh, complete)
    return fresh, complete


def get_track_page(query, page=0, limit=LIST_N):
    limit = max(1, min(int(limit or LIST_N), MAX_PAGE_LIMIT))
    page = max(0, int(page or 0))
    offset = page * limit
    if offset >= MAX_POOL:
        return [], False, page, limit
    need = min(MAX_POOL, offset + limit)
    pool, complete = get_search_pool(query, need)
    items = pool[offset:offset + limit]
    has_more = len(pool) >= offset + limit and offset + limit < MAX_POOL
    if complete and len(pool) <= offset + limit:
        # Keep hasMore true when a full page was returned; the next request will
        # simply come back empty and hide the button if the source had no more.
        has_more = len(pool) > offset + limit
    return items, has_more, page, limit


def effective_search_query(query, tab=""):
    q = (query or "").strip()
    hint = TAB_SEARCH_HINTS.get((tab or "").lower(), "")
    if q and hint and not re.search(r"(?<!\w)" + re.escape(hint) + r"(?!\w)", q, re.IGNORECASE):
        return (q + " " + hint).strip()[:160]
    return q[:120]


def fetch_track_info(vid):
    meta = get_meta_cached(vid)
    if meta and meta.get("title"):
        return meta
    if yt_dlp is None:
        return _make_track_obj(vid, vid, "", "", 0)
    opts = {"quiet": True, "no_warnings": True, "skip_download": True}
    with yt_dlp.YoutubeDL(opts) as ydl:
        info = ydl.extract_info(f"https://www.youtube.com/watch?v={vid}", download=False)
    raw_title = info.get("track") or info.get("title") or vid
    raw_artist = info.get("artist") or info.get("creator") or info.get("uploader") or info.get("channel") or ""
    g_artist, g_title = h.guess_artist_title(raw_title, raw_artist)
    thumb_url = info.get("thumbnail") or _best_thumb_url(info.get("thumbnails"), vid)
    return _make_track_obj(
        vid,
        g_title,
        g_artist or raw_artist,
        info.get("album") or "",
        info.get("duration") or 0,
        thumb_url,
        "youtube",
    )


def resolve_audio(vid, client=None):
    if yt_dlp is None:
        raise RuntimeError("yt-dlp is not installed")
    opts = {
        "quiet": True,
        "no_warnings": True,
        "format": "bestaudio[ext=m4a]/bestaudio[ext=webm]/bestaudio/best",
    }
    if client:
        opts["extractor_args"] = {"youtube": {"player_client": [client]}}
    with yt_dlp.YoutubeDL(opts) as ydl:
        info = ydl.extract_info(f"https://www.youtube.com/watch?v={vid}", download=False)
    # Keep metadata fresh while we already have it
    raw_title = info.get("track") or info.get("title") or vid
    raw_artist = info.get("artist") or info.get("uploader") or info.get("channel") or ""
    g_artist, g_title = h.guess_artist_title(raw_title, raw_artist)
    thumb_url = info.get("thumbnail") or _best_thumb_url(info.get("thumbnails"), vid)
    _make_track_obj(vid, g_title, g_artist or raw_artist, info.get("album") or "", info.get("duration") or 0, thumb_url)

    fmts = info.get("requested_formats") or [info]
    audio_fmt = fmts[-1]
    url = audio_fmt["url"]
    hdr = audio_fmt.get("http_headers") or info.get("http_headers") or {}
    return url, hdr, float(info.get("duration") or 0)


def audio_url_playable(url, hdr):
    """Verify an upstream googlevideo URL really serves bytes for this IP/headers.

    Some yt-dlp clients (e.g. android_vr, or web without a PO token) return a
    URL that resolves fine but answers 403 to ffmpeg. Probe with a tiny Range
    request so we can skip that client instead of failing playback/download.
    """
    if not url:
        return False
    headers = {str(k): str(v) for k, v in (hdr or {}).items()}
    headers.setdefault("User-Agent", h.USER_AGENT)
    headers.setdefault("Range", "bytes=0-1023")
    try:
        req = urllib.request.Request(url, headers=headers)
        with urllib.request.urlopen(req, timeout=8) as resp:
            code = getattr(resp, "status", 200)
            return code in (200, 206) and len(resp.read(64)) > 0
    except Exception:
        return False


def resolve_audio_with_fallback(vid, skip=None):
    last = "no client worked"
    for n, client in enumerate(CLIENTS):
        key = f"a:{vid}:{client}:{n}"
        if skip and key in skip:
            continue
        try:
            url, hdr, dur = cached(key, 1500, lambda c=client: resolve_audio(vid, c))
            if url and audio_url_playable(url, hdr):
                return url, hdr, dur, key, client
            if url:
                last = f"{client or 'default'}: upstream not playable (403/empty)"
                log("resolve probe failed", vid, last)
                with _cache_lock:
                    _cache.pop(key, None)
        except Exception as e:
            last = f"{client or 'default'}: {e}"
            log("resolve failed", vid, last[:150])
    raise RuntimeError(last)


def start_ffmpeg_mp3(url, hdr, start_sec=0.0, bitrate=DEFAULT_BITRATE):
    hs = "".join(f"{k}: {val}\r\n" for k, val in (hdr or {}).items())
    cmd = [FFMPEG, "-v", "error", "-nostdin"]
    if hs:
        cmd += ["-headers", hs]
    if start_sec > 0:
        cmd += ["-ss", f"{start_sec:.2f}"]
    cmd += [
        "-i", url,
        "-vn",
        "-c:a", "libmp3lame",
        "-b:a", f"{bitrate}k",
        "-ar", "44100",
        "-ac", "2",
        "-f", "mp3",
        "pipe:1",
    ]
    p = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, stdin=subprocess.DEVNULL, bufsize=0)
    errs = []

    def _read_stderr():
        try:
            errs.extend(p.stderr.read().decode("utf-8", "replace").splitlines()[-3:])
        except Exception:
            pass

    threading.Thread(target=_read_stderr, daemon=True).start()
    return p, errs


def fetch_cover_jpeg(vid, size=300):
    size = max(64, min(int(size or 300), 1024))
    meta = get_meta_cached(vid)
    urls = []
    if meta.get("thumb"):
        urls.append(meta["thumb"])
    urls.extend([
        f"https://i.ytimg.com/vi/{vid}/hqdefault.jpg",
        f"https://i.ytimg.com/vi/{vid}/mqdefault.jpg",
    ])
    for url in urls:
        if FFMPEG:
            vf = f"scale={size}:{size}:force_original_aspect_ratio=increase,crop={size}:{size}"
            cmd = [
                FFMPEG, "-v", "error", "-i", url,
                "-vf", vf,
                "-q:v", "4",
                "-pix_fmt", "yuvj420p",
                "-frames:v", "1",
                "-f", "mjpeg",
                "pipe:1",
            ]
            try:
                out = subprocess.run(cmd, capture_output=True, timeout=15).stdout
                if out and out[:2] == b"\xff\xd8":
                    return out
            except Exception:
                pass
        else:
            try:
                req = urllib.request.Request(url, headers={"User-Agent": h.USER_AGENT})
                with urllib.request.urlopen(req, timeout=10) as resp:
                    raw = resp.read()
                    if raw[:2] == b"\xff\xd8":
                        return raw
            except Exception:
                pass
    return b""


def get_lyrics_data(vid, title_override="", artist_override="", dur_override=0):
    meta = get_meta_cached(vid)
    if not meta and not title_override:
        try:
            meta = fetch_track_info(vid)
        except Exception:
            meta = {}
    title = title_override or meta.get("title") or ""
    artist = artist_override or meta.get("artist") or ""
    dur = float(dur_override or meta.get("dur") or 0)
    return h.fetch_lyrics(vid, title, artist, dur, ytm=YTM, ytdlp_mod=yt_dlp)


def clamp_bitrate(raw):
    try:
        br = int(raw or DEFAULT_BITRATE)
    except (ValueError, TypeError):
        br = DEFAULT_BITRATE
    if br in ALLOWED_BITRATES:
        return br
    return min(ALLOWED_BITRATES, key=lambda x: abs(x - br))


WEB_UI_HTML = r"""<!doctype html><html lang="vi"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>YTMusicServer · Termux</title>
<style>
:root{color-scheme:dark;--bg:#080d19;--card:#111b2d;--line:#26344a;--text:#edf3ff;--muted:#9eabc1;--blue:#4c9dff;--green:#44d49b;--red:#f06a6a}
*{box-sizing:border-box}body{margin:0;background:linear-gradient(155deg,#0d1830,var(--bg) 45%);color:var(--text);font:14px/1.45 system-ui,sans-serif;padding-bottom:32px}
.wrap{max-width:860px;margin:auto;padding:14px}.top{display:flex;justify-content:space-between;align-items:center;gap:10px;margin-bottom:12px}
.brand{font-weight:800;font-size:19px}.card{background:rgba(17,27,45,.95);border:1px solid var(--line);border-radius:16px;padding:14px;margin-bottom:12px}
.row{display:flex;gap:8px;flex-wrap:wrap;align-items:center}input{flex:1;min-width:160px;background:#0b1322;border:1px solid #34445d;border-radius:10px;padding:10px 12px;color:var(--text);font:inherit}
button,a.btn{display:inline-flex;align-items:center;justify-content:center;gap:6px;background:#1e2c44;border:1px solid #34445d;border-radius:10px;padding:9px 13px;color:var(--text);font:inherit;cursor:pointer;text-decoration:none;min-height:40px}
button.primary{background:var(--blue);border-color:var(--blue);color:#06152b;font-weight:700}
button:disabled{opacity:.5;cursor:default}
.chips{display:flex;gap:6px;overflow-x:auto;padding:8px 0 2px}.chip{padding:6px 12px;border-radius:99px;font-size:12.5px;white-space:nowrap}
.chip.active{background:var(--blue);border-color:var(--blue);color:#06152b;font-weight:700}
.list{display:grid;gap:7px;margin-top:8px}.item{display:flex;gap:10px;align-items:center;background:#0c1525;border:1px solid var(--line);border-radius:12px;padding:8px;cursor:pointer}
.item.active{border-color:#24614f;background:#10241f}
.item img{width:50px;height:50px;border-radius:8px;object-fit:cover;background:#1b2840;flex:none}
.info{min-width:0;flex:1}.title{font-weight:700;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}.sub{font-size:12px;color:var(--muted)}
.np{display:flex;gap:12px;align-items:center}.np img{width:80px;height:80px;border-radius:12px;object-fit:cover;background:#1b2840;flex:none}
audio{width:100%;margin-top:10px}.lyr{max-height:220px;overflow-y:auto;background:#08101e;border:1px solid var(--line);border-radius:10px;padding:10px;margin-top:10px;font-size:13.5px;line-height:1.7}
.lyr div.act{color:var(--blue);font-weight:700}.small{font-size:12px;color:var(--muted)}
.pager{display:flex;justify-content:center;align-items:center;gap:10px;margin-top:10px;min-height:42px}
</style></head><body><main class="wrap">
<header class="top"><div><div class="brand">♫ YTMusicServer</div><div class="small" id="srvInfo">Đang đọc trạng thái…</div></div></header>
<section class="card" id="npCard" style="display:none">
  <div class="np"><img id="npCover" alt=""><div class="info"><div class="title" id="npTitle"></div><div class="sub" id="npArtist"></div>
  <div class="row" style="margin-top:6px"><a class="btn" id="dlMp3" target="_blank">⬇ MP3</a><a class="btn" id="dlLrc" target="_blank">⬇ .lrc</a></div></div></div>
  <audio id="player" controls autoplay></audio>
  <div class="lyr" id="lyrBox">Chưa có lời bài hát.</div>
</section>
<section class="card">
  <form class="row" onsubmit="doSearch(event)"><input id="q" placeholder="Tìm bài hát, ca sĩ trên YouTube Music…"><button class="primary">Tìm</button></form>
  <div class="chips" id="tabs">
    <button type="button" class="chip active" data-tab="trending" onclick="loadFeed('trending',this)">Thịnh hành</button>
    <button type="button" class="chip" data-tab="vpop" onclick="loadFeed('vpop',this)">V-Pop</button>
    <button type="button" class="chip" data-tab="usuk" onclick="loadFeed('usuk',this)">US-UK</button>
    <button type="button" class="chip" data-tab="lofi" onclick="loadFeed('lofi',this)">Lo-Fi</button>
    <button type="button" class="chip" data-tab="ballad" onclick="loadFeed('ballad',this)">Ballad</button>
    <button type="button" class="chip" data-tab="remix" onclick="loadFeed('remix',this)">Remix</button>
  </div>
  <div class="list" id="results"><div class="small">Đang tải…</div></div>
</section></main>
<script>
const $=id=>document.getElementById(id);let lyrLines=[],curId='';
let items=[],curIndex=-1,curTrack=null,activeTab='trending',mode='feed',searchQ='',page=0,hasMore=false,loading=false,audioRetry=0;
function esc(s){return String(s??'').replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]))}
function fmt(s){s=Math.floor(s||0);return Math.floor(s/60)+':'+String(s%60).padStart(2,'0')}
async function loadStatus(){try{let d=await (await fetch('/api/status')).json();let t=`http://${d.localIp}:${d.port}`;if(d.publicUrl)t+=` · ${d.publicUrl}`;$('srvInfo').textContent=t}catch{}}
function setActiveTab(tab){document.querySelectorAll('#tabs .chip').forEach(c=>c.classList.toggle('active',c.getAttribute('data-tab')===tab))}
function renderPager(){
  const box=$('results');
  let old=document.getElementById('pager');if(old)old.remove();
  const p=document.createElement('div');p.className='pager';p.id='pager';
  if(hasMore){p.innerHTML='<button type="button" class="primary" onclick="nextPage()" '+(loading?'disabled':'')+'>'+(loading?'Đang tải…':'Trang tiếp theo →')+'</button>';}
  else if(items.length){p.innerHTML='<span class="small">Đã hết danh sách.</span>';}
  box.appendChild(p);
}
function render(){
  const box=$('results');
  if(!items.length){box.innerHTML='<div class="small">Không tìm thấy bài nào.</div>';return;}
  box.innerHTML=items.map((t,i)=>`<div class="item${i===curIndex?' active':''}" onclick="playIndex(${i})"><img src="/cover/${t.id}.jpg?size=130" loading="lazy" alt=""><div class="info"><div class="title">${esc(t.title)}</div><div class="sub">${esc(t.artist||'Unknown')} · ${fmt(t.dur)}</div></div></div>`).join('');
  renderPager();
}
function buildPath(kind,arg,pg){
  const limit=20;
  if(kind==='search'){
    let params=new URLSearchParams({q:arg||'',tab:activeTab,page:String(pg),limit:String(limit),meta:'1'});
    return '/api/search?'+params.toString();
  }
  let params=new URLSearchParams({tab:arg||activeTab,page:String(pg),limit:String(limit),meta:'1'});
  return '/api/feed?'+params.toString();
}
async function loadPage(kind,arg,pg,append){
  if(loading)return;
  loading=true;
  mode=kind;page=pg;
  const box=$('results');
  if(!append)box.innerHTML='<div class="small">'+(kind==='search'?'Đang tìm…':'Đang tải…')+'</div>';
  else renderPager();
  try{
    const res=await fetch(buildPath(kind,arg,pg));
    const d=await res.json();
    let got=Array.isArray(d)?d:(d.items||[]);
    if(!Array.isArray(d)&&typeof d.hasMore==='boolean')hasMore=d.hasMore;
    else hasMore=got.length>=20;
    if(append){const seen=new Set(items.map(t=>t.id));got=got.filter(t=>!seen.has(t.id));items=items.concat(got);}
    else{items=got;curIndex=-1;}
    render();
  }catch(e){
    if(!append)items=[];
    box.innerHTML='<div class="small">Lỗi tải danh sách: '+esc(e&&e.message||e)+'</div>';
  }finally{loading=false;renderPager();}
}
function loadFeed(tab,btn){
  activeTab=tab||'trending';setActiveTab(activeTab);
  if(btn){const qi=$('q');if(qi)qi.value='';}
  const q=btn?'':$('q').value.trim();
  if(q){searchQ=q;loadPage('search',q,0,false);}
  else{searchQ='';loadPage('feed',activeTab,0,false);}
}
function doSearch(e){
  e.preventDefault();
  const q=$('q').value.trim();if(!q)return;
  searchQ=q;loadPage('search',q,0,false);
}
function nextPage(){
  if(loading||!hasMore)return;
  loadPage(mode,mode==='search'?searchQ:activeTab,page+1,true);
}
function parseLrc(txt){let out=[];for(let line of String(txt||'').split(/\r?\n/)){let m=line.match(/^\[(\d+):(\d+(?:\.\d+)?)\](.*)$/);if(m)out.push({t:+m[1]*60+ +m[2],text:m[3].trim()})}return out}
async function playIndex(i){
  const t=items[i];if(!t)return;
  curIndex=i;curTrack=t;curId=t.id;audioRetry=0;
  document.querySelectorAll('#results .item').forEach(el=>el.classList.toggle('active',el===document.querySelectorAll('#results .item')[i]));
  $('npCard').style.display='block';$('npCover').src='/cover/'+t.id+'.jpg?size=300';$('npTitle').textContent=t.title;$('npArtist').textContent=t.artist||'';$('dlMp3').href='/download/'+t.id+'.mp3';$('dlLrc').href='/lyrics/'+t.id+'.lrc';
  const a=$('player');a.src='/stream/'+t.id+'.mp3';a.play().catch(()=>{});
  $('lyrBox').innerHTML='<div class="small">Đang tìm lời bài hát…</div>';lyrLines=[];
  try{let d=await (await fetch(`/api/lyrics/${t.id}?title=${encodeURIComponent(t.title)}&artist=${encodeURIComponent(t.artist||'')}&dur=${t.dur||0}`)).json();if(curId!==t.id)return;if(d.synced&&d.lrc){lyrLines=parseLrc(d.lrc);$('lyrBox').innerHTML=lyrLines.map((l,i)=>`<div id="ly${i}">${esc(l.text||'♪')}</div>`).join('')}else if(d.plain){$('lyrBox').innerHTML=esc(d.plain).replace(/\n/g,'<br>')}else{$('lyrBox').innerHTML='<div class="small">Chưa tìm thấy lời bài hát.</div>'}}catch{$('lyrBox').innerHTML='<div class="small">Lỗi tải lời bài hát.</div>'}
}
function replayCurrent(){
  if(!curTrack)return;
  const a=$('player');audioRetry++;
  a.src='/stream/'+curTrack.id+'.mp3?t=0&_='+Date.now();
  a.play().catch(()=>{});
  $('lyrBox').innerHTML='<div class="small">Đang phát lại từ đầu…</div>';lyrLines=[];
  fetch(`/api/lyrics/${curTrack.id}?title=${encodeURIComponent(curTrack.title)}&artist=${encodeURIComponent(curTrack.artist||'')}&dur=${curTrack.dur||0}`).then(r=>r.json()).then(d=>{if(curId!==curTrack.id)return;if(d.synced&&d.lrc){lyrLines=parseLrc(d.lrc);$('lyrBox').innerHTML=lyrLines.map((l,i)=>`<div id="ly${i}">${esc(l.text||'♪')}</div>`).join('')}else if(d.plain){$('lyrBox').innerHTML=esc(d.plain).replace(/\n/g,'<br>')}else{$('lyrBox').innerHTML='<div class="small">Chưa tìm thấy lời bài hát.</div>'}}).catch(()=>{});
}
async function autoNext(){
  if(curIndex>=0&&curIndex+1<items.length){playIndex(curIndex+1);return;}
  if(hasMore&&!loading){
    await loadPage(mode,mode==='search'?searchQ:activeTab,page+1,true);
    if(curIndex+1<items.length){playIndex(curIndex+1);return;}
  }
  if(curTrack)replayCurrent();
}
$('player').addEventListener('timeupdate',()=>{if(!lyrLines.length)return;let t=$('player').currentTime,idx=0;for(let i=0;i<lyrLines.length;i++){if(lyrLines[i].t<=t)idx=i;else break}document.querySelectorAll('#lyrBox div.act').forEach(el=>el.classList.remove('act'));let el=$('ly'+idx);if(el){el.classList.add('act');el.scrollIntoView({block:'center',behavior:'smooth'})}});
$('player').addEventListener('ended',()=>{
  if(!curTrack)return;
  const a=$('player');
  if(curTrack.dur>20&&a.currentTime+5<curTrack.dur*0.8&&audioRetry<2){replayCurrent();return;}
  audioRetry=0;autoNext();
});
$('player').addEventListener('error',()=>{if(curTrack&&audioRetry<2)replayCurrent();});
loadStatus();loadPage('feed','trending',0,false);
</script></body></html>"""


def content_disposition(disp, filename, fallback):
    """Build an ASCII-only Content-Disposition header (HTTP headers are Latin-1).

    Includes an RFC 5987 filename* with the original UTF-8 name for browsers,
    plus a safe ASCII fallback filename for older clients (e.g. ESP32).
    """
    ascii_name = "".join(
        c if 32 <= ord(c) < 127 and c not in '"\\' else "_" for c in (filename or "")
    ).strip(" .") or fallback
    quoted = urllib.parse.quote(filename or fallback, safe="")
    return f'{disp}; filename="{ascii_name}"; filename*=UTF-8\'\'{quoted}'


def mp3_cache_path(vid, br):
    return os.path.join(MP3_CACHE_DIR, f"{vid}_{int(br)}.mp3")


_MP3_BR_MPEG1_L3 = (0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0)
_MP3_BR_MPEG2_L3 = (0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0)
_MP3_SR = {
    3: (44100, 48000, 32000),  # MPEG1
    2: (22050, 24000, 16000),  # MPEG2
    0: (11025, 12000, 8000),   # MPEG2.5
}


def _mp3_frame_info(hdr):
    """Decode a 4-byte MPEG Layer III frame header -> (frame_len, samples, rate)."""
    if len(hdr) < 4 or hdr[0] != 0xFF or (hdr[1] & 0xE0) != 0xE0:
        return None
    ver = (hdr[1] >> 3) & 3
    layer = (hdr[1] >> 1) & 3
    if ver == 1 or layer != 1:  # only Layer III (libmp3lame output)
        return None
    bri = (hdr[2] >> 4) & 15
    sri = (hdr[2] >> 2) & 3
    pad = (hdr[2] >> 1) & 1
    if bri in (0, 15) or sri == 3:
        return None
    br = (_MP3_BR_MPEG1_L3 if ver == 3 else _MP3_BR_MPEG2_L3)[bri] * 1000
    sr = _MP3_SR[ver][sri]
    samples = 1152 if ver == 3 else 576
    if br <= 0 or sr <= 0:
        return None
    flen = (samples // 8) * br // sr + pad
    if flen < 24:
        return None
    return flen, samples, sr


def mp3_offset_for_time(path, t, br=128):
    """Return the byte offset of the MPEG frame covering second `t` (frame aligned)."""
    if t <= 0:
        return 0
    try:
        import mmap
        size = os.path.getsize(path)
        if size <= 4:
            return 0
        with open(path, "rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as mm:
            pos = 0
            if size >= 10 and bytes(mm[:3]) == b"ID3":
                hdr = bytes(mm[:10])
                tag_size = ((hdr[6] & 0x7F) << 21) | ((hdr[7] & 0x7F) << 14) | \
                           ((hdr[8] & 0x7F) << 7) | (hdr[9] & 0x7F)
                end = 10 + tag_size + (10 if (hdr[5] & 0x10) else 0)
                if 0 < end < size:
                    pos = end
            end = size
            if size > 128 and bytes(mm[size - 128:size - 125]) == b"TAG":
                end = size - 128
            info = _mp3_frame_info(mm[pos:pos + 4]) if pos + 4 <= end else None
            if not info:
                limit = min(end - 4, pos + 16384)
                scan = pos + 1
                while scan < limit:
                    if mm[scan] == 0xFF and _mp3_frame_info(mm[scan:scan + 4]):
                        pos = scan
                        info = _mp3_frame_info(mm[pos:pos + 4])
                        break
                    scan += 1
            if not info:
                fallback = pos + int(t * int(br) * 1000 / 8)
                return min(max(0, fallback), max(0, size - 1))
            acc = 0.0
            target = float(t)
            frames = 0
            while pos + 4 <= end and frames < 600000:
                info = _mp3_frame_info(mm[pos:pos + 4])
                if not info:
                    nxt = mm.find(b"\xff", pos + 1, min(end, pos + 16384))
                    while nxt >= 0 and (nxt + 4 > end or not _mp3_frame_info(mm[nxt:nxt + 4])):
                        nxt = mm.find(b"\xff", nxt + 1, min(end, pos + 16384))
                    if nxt < 0:
                        break
                    pos = nxt
                    continue
                flen, samples, sr = info
                frame_dur = samples / float(sr)
                if acc + frame_dur >= target:
                    return pos
                acc += frame_dur
                pos += flen
                frames += 1
            return min(pos, max(0, size - 1))
    except Exception:
        try:
            with open(path, "rb") as f:
                sz = f.seek(0, os.SEEK_END)
            return min(max(0, int(t * int(br) * 1000 / 8)), max(0, sz - 1))
        except OSError:
            return 0


def _stop_proc(proc):
    if proc is None:
        return
    try:
        if proc.poll() is None:
            proc.kill()
    except OSError:
        pass
    try:
        proc.wait(timeout=3)
    except Exception:
        pass


def _begin_stream(client_ip):
    ev = threading.Event()
    with _stream_lock:
        old = _active_streams.get(client_ip)
        if old is not None:
            old.set()
        _active_streams[client_ip] = ev
    return ev


def _end_stream(client_ip, ev):
    with _stream_lock:
        if _active_streams.get(client_ip) is ev:
            _active_streams.pop(client_ip, None)


def mp3_cache_cleanup(keep_path=None, cleanup_parts=False):
    """Cap the MP3 cache and remove orphaned temporary .part files."""
    now = time.time()
    try:
        entries = []
        total = 0
        for e in os.scandir(MP3_CACHE_DIR):
            if not e.is_file():
                continue
            try:
                st = e.stat()
            except OSError:
                continue
            if e.name.endswith(".part"):
                if cleanup_parts or (now - st.st_mtime) >= MP3_PART_MAX_AGE:
                    try:
                        os.remove(e.path)
                    except OSError:
                        pass
                continue
            if not e.name.endswith(".mp3"):
                continue
            entries.append((st.st_mtime, st.st_size, e.path))
            total += st.st_size
        if total <= MAX_MP3_CACHE_BYTES:
            return
        entries.sort()
        for _mt, size, path in entries:
            if total <= MAX_MP3_CACHE_BYTES:
                break
            if keep_path and path == keep_path:
                continue
            try:
                os.remove(path)
                total -= size
            except OSError:
                pass
    except OSError:
        pass


def encode_mp3_file(vid, br, tmp_path):
    """Resolve upstream audio (with client fallback) and transcode to tmp_path."""
    skip = set()
    fails = {}
    last_err = "no client worked"
    for _attempt in range(max(1, len(CLIENTS) + 2)):
        url, hdr, _dur, key, client = resolve_audio_with_fallback(vid, skip)
        hs = "".join(f"{k}: {val}\r\n" for k, val in (hdr or {}).items())
        cmd = [FFMPEG, "-y", "-v", "error", "-nostdin"]
        if hs:
            cmd += ["-headers", hs]
        cmd += ["-i", url, "-vn", "-c:a", "libmp3lame", "-b:a", f"{br}k", "-ar", "44100", "-ac", "2", "-f", "mp3", tmp_path]
        try:
            res = subprocess.run(cmd, capture_output=True, timeout=180)
        except subprocess.TimeoutExpired:
            res = None
            last_err = "ffmpeg timeout"
        if res is not None and res.returncode == 0 and os.path.exists(tmp_path) and os.path.getsize(tmp_path) > 0:
            if os.path.getsize(tmp_path) > MAX_DOWNLOAD_BYTES:
                try:
                    os.remove(tmp_path)
                except OSError:
                    pass
                raise RuntimeError("File vuot gioi han 24 MB")
            return client
        if res is not None and res.returncode != 0:
            last_err = res.stderr.decode("utf-8", "replace")[:200]
        fails[key] = fails.get(key, 0) + 1
        if fails[key] >= 2:
            skip.add(key)
        with _cache_lock:
            _cache.pop(key, None)
        try:
            if os.path.exists(tmp_path):
                os.remove(tmp_path)
        except OSError:
            pass
        log("download retry", vid, f"({client or 'default'})", last_err)
        time.sleep(0.3)
    raise RuntimeError("ffmpeg encode failed: " + last_err)


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, fmt, *args):
        pass

    def _cors(self):
        self.send_header("Access-Control-Allow-Origin", "*")
        self.send_header("Access-Control-Allow-Methods", "GET, OPTIONS")
        self.send_header("Access-Control-Allow-Headers", "Content-Type")

    def send_body(self, code, ctype, body, extra_headers=None):
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self._cors()
        for k, v in (extra_headers or {}).items():
            self.send_header(k, v)
        self._resp_started = True
        self.end_headers()
        self.wfile.write(body)

    def send_json(self, obj, code=200):
        raw = json.dumps(obj, ensure_ascii=False, separators=(",", ":")).encode("utf-8")
        self.send_body(code, "application/json; charset=utf-8", raw)

    def do_OPTIONS(self):
        self.send_response(204)
        self._cors()
        self._resp_started = True
        self.end_headers()

    def do_GET(self):
        u = urllib.parse.urlparse(self.path)
        q = urllib.parse.parse_qs(u.query)
        p = u.path
        try:
            if p == "/" or p == "/index.html":
                self.send_body(200, "text/html; charset=utf-8", WEB_UI_HTML.encode("utf-8"))
            elif p == "/api/status":
                with _stream_lock:
                    active_streams = len(_active_streams)
                self.send_json({
                    "ok": True,
                    "version": VERSION,
                    "host": _state["host"],
                    "localIp": _state["local_ip"],
                    "allIps": _state["all_ips"],
                    "port": _state["port"],
                    "udpPort": _state["udp_port"],
                    "localUrl": f"http://{_state['local_ip']}:{_state['port']}",
                    "publicUrl": _state["public_url"],
                    "ffmpeg": bool(FFMPEG),
                    "ytDlp": yt_dlp is not None,
                    "ytMusicApi": YTM is not None,
                    "cloudflared": bool(CLOUDFLARED),
                    "uptimeSec": int(time.time() - _state["started_at"]),
                    "cacheEntries": len(_cache),
                    "activeStreams": active_streams,
                })
            elif p == "/api/feed":
                tab = q.get("tab", ["trending"])[0].lower()
                if tab not in TABS:
                    tab = "trending"
                query = TABS[tab]
                page = int(q.get("page", ["0"])[0] or 0)
                limit = int(q.get("limit", [str(LIST_N)])[0] or LIST_N)
                log("feed", tab, "page", page)
                items, has_more, page, limit = get_track_page(query, page, limit)
                if q.get("meta", ["0"])[0] in ("1", "true", "yes"):
                    self.send_json({"items": items, "page": page, "limit": limit,
                                    "hasMore": has_more, "tab": tab, "query": query})
                else:
                    self.send_json(items)
            elif p == "/api/search":
                query = q.get("q", [""])[0].strip()[:120]
                tab = q.get("tab", [""])[0].lower()
                query = effective_search_query(query, tab)
                page = int(q.get("page", ["0"])[0] or 0)
                limit = int(q.get("limit", [str(LIST_N)])[0] or LIST_N)
                log("search", query, "page", page)
                if query:
                    items, has_more, page, limit = get_track_page(query, page, limit)
                else:
                    items, has_more = [], False
                    limit = max(1, min(limit, MAX_PAGE_LIMIT))
                    page = max(0, page)
                if q.get("meta", ["0"])[0] in ("1", "true", "yes"):
                    self.send_json({"items": items, "page": page, "limit": limit,
                                    "hasMore": has_more, "query": query})
                else:
                    self.send_json(items)
            elif p.startswith("/api/track/"):
                vid = p[11:]
                if not valid_vid(vid):
                    self.send_body(400, "text/plain", b"invalid id")
                    return
                info = cached(f"m:{vid}", 1800, lambda: fetch_track_info(vid))
                self.send_json(info)
            elif p.startswith("/cover/") and p.endswith(".jpg"):
                vid = p[7:-4]
                if not valid_vid(vid):
                    self.send_body(400, "text/plain", b"invalid id")
                    return
                size = int(q.get("size", ["300"])[0] or 300)
                size = max(64, min(size, 1024))
                jpg = cached(f"c:{vid}:{size}", 3600, lambda: fetch_cover_jpeg(vid, size))
                if jpg:
                    self.send_body(200, "image/jpeg", jpg, {"Cache-Control": "public, max-age=3600"})
                else:
                    self.send_body(404, "text/plain", b"no cover")
            elif p.startswith("/api/lyrics/"):
                vid = p[12:]
                if not valid_vid(vid):
                    self.send_body(400, "text/plain", b"invalid id")
                    return
                title_o = q.get("title", [""])[0].strip()
                artist_o = q.get("artist", [""])[0].strip()
                dur_o = float(q.get("dur", ["0"])[0] or 0)
                ck = f"l:{vid}:{title_o}:{artist_o}"
                data = cached(ck, 3600, lambda: get_lyrics_data(vid, title_o, artist_o, dur_o))
                self.send_json(data)
            elif p.startswith("/lyrics/") and p.endswith(".lrc"):
                vid = p[8:-4]
                if not valid_vid(vid):
                    self.send_body(400, "text/plain", b"invalid id")
                    return
                data = cached(f"l:{vid}::", 3600, lambda: get_lyrics_data(vid))
                text = (data.get("lrc") or data.get("plain") or "").strip()
                if text:
                    meta = get_meta_cached(vid)
                    fname = h.safe_filename(f"{meta.get('artist','') + ' - ' if meta.get('artist') else ''}{meta.get('title') or vid}", ".lrc")
                    self.send_body(
                        200,
                        "text/plain; charset=utf-8",
                        text.encode("utf-8"),
                        {"Content-Disposition": content_disposition("inline", fname, f"{vid}.lrc")},
                    )
                else:
                    self.send_body(404, "text/plain; charset=utf-8", "Chưa tìm thấy lời bài hát".encode("utf-8"))
            elif p.startswith("/api/audio_url/"):
                vid = p[15:]
                if not valid_vid(vid):
                    self.send_body(400, "text/plain", b"invalid id")
                    return
                url, hdr, dur, _k, client = resolve_audio_with_fallback(vid)
                self.send_json({"id": vid, "url": url, "headers": hdr, "dur": dur, "client": client or "default"})
            elif p.startswith("/stream/"):
                vid = p[8:]
                if vid.endswith(".mp3"):
                    vid = vid[:-4]
                if not valid_vid(vid):
                    self.send_body(400, "text/plain", b"invalid id")
                    return
                t = max(0.0, float(q.get("t", ["0"])[0] or 0))
                br = clamp_bitrate(q.get("br", [str(DEFAULT_BITRATE)])[0])
                self.stream_mp3(vid, t, br)
            elif p.startswith("/download/"):
                vid = p[10:]
                if vid.endswith(".mp3"):
                    vid = vid[:-4]
                if not valid_vid(vid):
                    self.send_body(400, "text/plain", b"invalid id")
                    return
                br = clamp_bitrate(q.get("br", [str(DEFAULT_BITRATE)])[0])
                self.download_mp3(vid, br)
            else:
                self.send_body(404, "text/plain", b"not found")
        except (BrokenPipeError, ConnectionResetError, ConnectionAbortedError):
            pass
        except Exception as e:
            log("error", self.path, repr(e))
            if getattr(self, "_resp_started", False):
                # Headers/part of the response already went out; do not append
                # a second HTTP response (would duplicate Content-Length).
                self.close_connection = True
                return
            try:
                self.send_body(500, "text/plain; charset=utf-8", str(e).encode("utf-8", "replace")[:300])
            except OSError:
                pass

    def serve_cached_mp3(self, vid, path, t, br):
        """Serve a complete cached MP3 as a seekable HTTP file (Range friendly)."""
        try:
            size = os.path.getsize(path)
        except OSError:
            return False
        if size <= 0:
            return False
        start, end = 0, size - 1
        partial = False
        rng = (self.headers.get("Range") or "").strip()
        if rng:
            m = re.match(r"bytes=(\d*)-(\d*)$", rng)
            if m:
                s_txt, e_txt = m.groups()
                if s_txt:
                    start = int(s_txt)
                    if e_txt:
                        end = min(int(e_txt), size - 1)
                elif e_txt:
                    n = int(e_txt)
                    start = max(0, size - n)
        if start >= size:
            self.send_response(416)
            self.send_header("Content-Range", f"bytes */{size}")
            self.send_header("Content-Length", "0")
            self._cors()
            self._resp_started = True
            self.end_headers()
            return True
        if t > 0 and start == 0:
            off = mp3_offset_for_time(path, t, br)
            if 0 < off < size:
                start = off
        if start > 0:
            partial = True
            end = size - 1 if end < start else end
        length = max(0, end - start + 1)
        ua = self.headers.get("User-Agent", "")
        paced = ("VLC" in ua) or ("ESP32" in ua)
        self.send_response(206 if partial else 200)
        self.send_header("Content-Type", "audio/mpeg")
        self.send_header("Content-Length", str(length))
        self.send_header("Accept-Ranges", "bytes")
        self.send_header("Cache-Control", "no-store")
        self.send_header("Connection", "close")
        if partial:
            self.send_header("Content-Range", f"bytes {start}-{end}/{size}")
        self._cors()
        self._resp_started = True
        self.close_connection = True
        self.end_headers()
        log("stream", vid, f"cached {start}-{end}/{size} (t={t:.0f}s)")
        remaining = length
        sent = 0
        # ESP32-AudioI2S asks for Connection: keep-alive and reads only as fast
        # as its small audio buffer drains. Sending a whole 3-6 MB cached file
        # as fast as TCP allows fills the kernel/socket buffers and leaves the
        # ESP in long zero-window stalls. Pace to the MP3 bitrate with a short
        # initial burst so playback stays fed without backing up the socket.
        rate = max(32, int(br or DEFAULT_BITRATE)) * 1000.0 / 8.0
        started = time.monotonic()
        burst = 49152
        try:
            with open(path, "rb") as f:
                f.seek(start)
                while remaining > 0:
                    chunk = f.read(min(8192, remaining))
                    if not chunk:
                        break
                    self.wfile.write(chunk)
                    sent += len(chunk)
                    remaining -= len(chunk)
                    if paced and sent > burst:
                        delay = started + (sent / rate) - time.monotonic()
                        if delay > 0:
                            time.sleep(min(delay, 0.5))
        except (BrokenPipeError, ConnectionResetError, ConnectionAbortedError, OSError):
            log("stream", vid, f"cached stopped ({sent // 1024} KB)")
        return True

    def _read_proc_chunk(self, proc, size, cancel_event):
        if proc is None or proc.stdout is None:
            return b""
        try:
            fd = proc.stdout.fileno()
        except (OSError, ValueError):
            return proc.stdout.read(size)
        while not cancel_event.is_set():
            try:
                ready, _, _ = select.select([fd], [], [], 0.5)
            except (OSError, ValueError):
                return b""
            if ready:
                try:
                    return proc.stdout.read(size)
                except (OSError, ValueError):
                    return b""
            if proc.poll() is not None:
                try:
                    return proc.stdout.read(size)
                except (OSError, ValueError):
                    return b""
        return b""

    def stream_mp3(self, vid, t, br):
        cache_path = mp3_cache_path(vid, br)
        if os.path.exists(cache_path) and os.path.getsize(cache_path) > 0:
            if self.serve_cached_mp3(vid, cache_path, t, br):
                return
        if not FFMPEG:
            raise RuntimeError("ffmpeg not found. Run: pkg install ffmpeg")
        client_ip = self.client_address[0] if self.client_address else ""
        cancel_event = _begin_stream(client_ip)
        proc = None
        first = b""
        sent = 0
        cache_tmp = None
        cache_file = None
        cache_done = False
        try:
            # Send headers before the cache-miss work (yt-dlp resolve + ffmpeg
            # first chunk). ESP32 Audio::loop() otherwise blocks in readHeader()
            # for seconds and its single-threaded web UI looks disconnected.
            self.send_response(200)
            self.send_header("Content-Type", "audio/mpeg")
            self.send_header("Cache-Control", "no-store")
            self.send_header("Connection", "close")
            self._cors()
            self._resp_started = True
            self.end_headers()
            self.close_connection = True
            try:
                self.wfile.flush()
            except OSError:
                return

            skip = set()
            fails = {}
            last_err = "no client worked"
            for _attempt in range(max(1, len(CLIENTS) + 2)):
                if cancel_event.is_set():
                    log("stream", vid, "superseded before resolve")
                    return
                url, hdr, dur, key, client = resolve_audio_with_fallback(vid, skip)
                if cancel_event.is_set():
                    log("stream", vid, "superseded after resolve")
                    return
                tt = max(0.0, min(t, max(0.0, dur - 1))) if dur > 0 else t
                log("stream", vid, f"from {tt:.0f}s @ {br}k ({client or 'default'})")
                proc, errs = start_ffmpeg_mp3(url, hdr, tt, br)
                first = self._read_proc_chunk(proc, 4096, cancel_event)
                if cancel_event.is_set():
                    log("stream", vid, "superseded while starting")
                    return
                if first:
                    break
                _stop_proc(proc)
                proc = None
                fails[key] = fails.get(key, 0) + 1
                if fails[key] >= 2:
                    skip.add(key)
                with _cache_lock:
                    _cache.pop(key, None)
                last_err = " | ".join(errs)[:200]
                log("stream retry", vid, f"({client or 'default'})", last_err)
                time.sleep(0.3)
            if not first:
                log("stream", vid, "failed:", last_err)
                return
            sent = len(first)
            if t <= 0:
                try:
                    os.makedirs(MP3_CACHE_DIR, exist_ok=True)
                    fd, cache_tmp = tempfile.mkstemp(prefix="ytm_stream_", suffix=".part", dir=MP3_CACHE_DIR)
                    os.close(fd)
                    cache_file = open(cache_tmp, "wb")
                except OSError:
                    cache_tmp = None
                    cache_file = None
            try:
                self.wfile.write(first)
                if cache_file:
                    cache_file.write(first)
                while True:
                    chunk = self._read_proc_chunk(proc, 8192, cancel_event)
                    if cancel_event.is_set():
                        log("stream", vid, f"superseded after {sent // 1024} KB")
                        break
                    if not chunk:
                        break
                    self.wfile.write(chunk)
                    sent += len(chunk)
                    if cache_file:
                        if sent > MAX_DOWNLOAD_BYTES:
                            try:
                                cache_file.close()
                            except OSError:
                                pass
                            cache_file = None
                            try:
                                os.remove(cache_tmp)
                            except OSError:
                                pass
                            cache_tmp = None
                        else:
                            cache_file.write(chunk)
                if cache_file:
                    cache_file.close()
                    cache_file = None
                    proc_ok = False
                    if proc is not None:
                        try:
                            proc.wait(timeout=3)
                        except Exception:
                            pass
                        proc_ok = (proc.returncode == 0)
                    if (cache_tmp and sent > 0 and proc_ok and
                            not cancel_event.is_set() and not os.path.exists(cache_path)):
                        try:
                            os.replace(cache_tmp, cache_path)
                            cache_done = True
                            cache_tmp = None
                            mp3_cache_cleanup(keep_path=cache_path)
                            log("stream", vid, f"cached after live stream ({sent // 1024} KB)")
                        except OSError:
                            pass
                log("stream", vid, f"ended ({sent // 1024} KB)")
            except OSError:
                log("stream", vid, f"client stopped ({sent // 1024} KB)")
        finally:
            _stop_proc(proc)
            if cache_file:
                try:
                    cache_file.close()
                except OSError:
                    pass
            if cache_tmp and not cache_done:
                try:
                    os.remove(cache_tmp)
                except OSError:
                    pass
            _end_stream(client_ip, cancel_event)

    def download_mp3(self, vid, br):
        if not FFMPEG:
            raise RuntimeError("ffmpeg not found. Run: pkg install ffmpeg")
        meta = get_meta_cached(vid)
        label = f"{meta.get('artist', '') + ' - ' if meta.get('artist') else ''}{meta.get('title') or vid}"
        fname = h.safe_filename(label, ".mp3")
        cache_path = mp3_cache_path(vid, br)
        cached_ok = os.path.exists(cache_path) and os.path.getsize(cache_path) > 0
        if not cached_ok:
            os.makedirs(MP3_CACHE_DIR, exist_ok=True)
            with _download_lock:
                if not (os.path.exists(cache_path) and os.path.getsize(cache_path) > 0):
                    tmp_fd, tmp_path = tempfile.mkstemp(prefix="ytm_", suffix=".part", dir=MP3_CACHE_DIR)
                    os.close(tmp_fd)
                    try:
                        log("download", vid, f"@ {br}k -> {fname} (encoding)")
                        client = encode_mp3_file(vid, br, tmp_path)
                        os.replace(tmp_path, cache_path)
                        log("download", vid, f"cached ({client or 'default'})")
                    finally:
                        if os.path.exists(tmp_path):
                            try:
                                os.remove(tmp_path)
                            except OSError:
                                pass
                    mp3_cache_cleanup(keep_path=cache_path)
        size = os.path.getsize(cache_path)
        if size > MAX_DOWNLOAD_BYTES:
            self.send_body(413, "text/plain; charset=utf-8", "File vuot gioi han 24 MB".encode("utf-8"))
            return
        self.send_response(200)
        self.send_header("Content-Type", "audio/mpeg")
        self.send_header("Content-Length", str(size))
        self.send_header("Content-Disposition", content_disposition("attachment", fname, f"{vid}.mp3"))
        self._cors()
        self._resp_started = True
        self.end_headers()
        with open(cache_path, "rb") as f:
            while True:
                chunk = f.read(16384)
                if not chunk:
                    break
                self.wfile.write(chunk)


def udp_responder(udp_port, http_port):
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    try:
        s.bind(("", udp_port))
    except OSError as e:
        log(f"warn: UDP discovery disabled on port {udp_port}: {e}")
        return
    while True:
        data, addr = s.recvfrom(64)
        if data.startswith(b"YTMUSRV?") or data.startswith(b"YTSRV?"):
            reply = f"YTMUSRV {http_port}" if data.startswith(b"YTMUSRV?") else f"YTSRV {http_port}"
            s.sendto(reply.encode(), addr)
            log("discovery:", addr[0], "->", reply)


def start_cloudflare_tunnel(port):
    if not CLOUDFLARED:
        log("warn: cloudflared not found! Install on Termux: pkg install cloudflared")
        return None
    cmd = [CLOUDFLARED, "tunnel", "--no-autoupdate", "--url", f"http://127.0.0.1:{port}"]
    proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, bufsize=1)
    _state["tunnel_proc"] = proc

    def reader():
        for line in proc.stdout:
            m = TRYCF_RE.search(line)
            if m and not _state["public_url"]:
                _state["public_url"] = m.group(0)
                write_server_info()
                print("\n" + "*" * 62)
                print(f" Cloudflare Public URL: {_state['public_url']}")
                print(f" (Da luu vao {INFO_FILE})")
                print("*" * 62 + "\n", flush=True)

    threading.Thread(target=reader, daemon=True).start()
    return proc


def main():
    parser = argparse.ArgumentParser(description="YouTube Music Server for Termux & ESP32")
    parser.add_argument("--host", default=DEFAULT_HOST, help="Bind host (default 0.0.0.0)")
    parser.add_argument("--port", type=int, default=DEFAULT_PORT, help="HTTP port (default 8765)")
    parser.add_argument("--udp-port", type=int, default=DEFAULT_UDP_PORT, help="UDP discovery port (default 8766)")
    parser.add_argument("--tunnel", action="store_true", help="Auto-start Cloudflare Quick Tunnel")
    args = parser.parse_args()

    if not yt_dlp:
        print("LOI: chua cai yt-dlp. Chay: pip install yt-dlp")
        sys.exit(1)
    if not FFMPEG:
        print("CANH BAO: khong tim thay ffmpeg! Hay chay: pkg install ffmpeg")

    _state["host"] = args.host
    _state["port"] = args.port
    _state["udp_port"] = args.udp_port
    _state["local_ip"] = h.local_ip()
    _state["all_ips"] = h.all_local_ips()
    write_server_info()
    try:
        os.makedirs(MP3_CACHE_DIR, exist_ok=True)
    except OSError:
        pass
    mp3_cache_cleanup(cleanup_parts=True)

    threading.Thread(target=udp_responder, args=(args.udp_port, args.port), daemon=True).start()

    srv = ThreadingHTTPServer((args.host, args.port), Handler)
    srv.daemon_threads = True

    def cleanup(_sig=None, _frm=None):
        tp = _state.get("tunnel_proc")
        if tp and tp.poll() is None:
            tp.terminate()
        sys.exit(0)

    signal.signal(signal.SIGINT, cleanup)
    signal.signal(signal.SIGTERM, cleanup)

    print("=" * 62)
    print(f" YTMusicServer v{VERSION} dang chay!")
    print(f" Bind:       {args.host}:{args.port}")
    print(f" Local IP:   {_state['local_ip']}")
    print(f" All IPs:    {', '.join(_state['all_ips'])}")
    print(f" Port HTTP:  {args.port}  |  UDP Discovery: {args.udp_port}")
    print(f" Mo tren DT: http://{_state['local_ip']}:{args.port}")
    print(f" ytmusicapi: {'BAT' if YTM else 'TAT (dung fallback yt-dlp)'}")
    print(f" ffmpeg:     {FFMPEG or 'KHONG CO'}")
    print(f" Thong tin da luu tai: {INFO_FILE}")
    print("=" * 62, flush=True)

    if args.tunnel:
        start_cloudflare_tunnel(args.port)

    srv.serve_forever()


if __name__ == "__main__":
    main()
