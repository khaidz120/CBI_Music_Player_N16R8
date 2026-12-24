#pragma once
#include <Arduino.h>

// Offline mobile-first Web UI stored in Flash (PROGMEM) and streamed via server.send_P()
// No CDN, no external fonts, no external JS/CSS. All icons are compact inline SVGs.
const char ADMIN_HTML[] PROGMEM = R"webhtml(<!doctype html><html lang="vi"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover"><title>music DIY by khaidz</title>
<style>
:root{color-scheme:dark;--bg:#080d19;--panel:#111b2d;--panel2:#0c1525;--line:#26344a;--text:#edf3ff;--muted:#9eabc1;--blue:#4c9dff;--green:#44d49b;--amber:#f5b951;--red:#f06a6a;--r:16px}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
body{margin:0;background:linear-gradient(155deg,#0d1830,var(--bg) 42%);color:var(--text);font:14px/1.45 system-ui,-apple-system,sans-serif;min-height:100vh;padding-bottom:76px;overflow-x:hidden}
.wrap{max-width:920px;margin:auto;padding:12px 14px 20px}
.top{display:flex;justify-content:space-between;align-items:center;gap:10px;padding:4px 0 12px}
.brand{font-weight:800;font-size:18px;letter-spacing:-.2px;display:flex;align-items:center;gap:7px}
.status{font-size:11.5px;color:var(--muted);text-align:right;line-height:1.35}
.toast{position:fixed;top:12px;left:50%;transform:translateX(-50%);z-index:1200;background:#16253c;border:1px solid var(--blue);color:var(--text);padding:10px 16px;border-radius:12px;box-shadow:0 10px 28px #0008;display:none;max-width:92vw;font-size:13px;text-align:center}
.toast.err{border-color:var(--red)}.toast.ok{border-color:var(--green)}
.view{display:none}.view.active{display:block}
.card{background:rgba(17,27,45,.95);border:1px solid var(--line);border-radius:var(--r);padding:14px;margin-bottom:12px;box-shadow:0 10px 26px #0004}
h2{font-size:16px;margin:0 0 10px;display:flex;align-items:center;justify-content:space-between;gap:8px}
h3{font-size:13.5px;margin:14px 0 6px;color:#c9d7ef}
.muted{color:var(--muted)}.small{font-size:12px}.xs{font-size:11px}
button,.btn{display:inline-flex;align-items:center;justify-content:center;gap:6px;border:1px solid #34445d;border-radius:11px;background:#1e2c44;color:var(--text);min-height:42px;padding:8px 13px;font:inherit;cursor:pointer;text-decoration:none;white-space:nowrap}
button.sm{min-height:34px;padding:5px 10px;font-size:12.5px;border-radius:9px}
button.ico{min-width:42px;min-height:42px;padding:0;border-radius:11px}
button.primary{background:var(--blue);border-color:var(--blue);color:#06152b;font-weight:700}
button.green{background:#173b2f;border-color:var(--green);color:#8df0c4}
button.danger{background:#3d1d22;border-color:#7d333c;color:#ffb4b4}
button.ghost{background:transparent;border-color:transparent}
button:disabled{opacity:.5;cursor:not-allowed}
button:active:not(:disabled){transform:scale(.97)}
input,select,textarea{background:#0b1322;border:1px solid #34445d;border-radius:10px;padding:9px 11px;color:var(--text);font:inherit;max-width:100%;min-height:42px}
input[type=range]{padding:0;accent-color:var(--blue);width:100%;min-height:32px}
input[type=checkbox]{width:18px;height:18px;min-height:auto;accent-color:var(--blue)}
.row{display:flex;gap:8px;align-items:center;flex-wrap:wrap;margin:8px 0}
.row>input:not([type=checkbox]):not([type=range]),.row>select{flex:1;min-width:120px}
.divider{height:1px;background:var(--line);margin:12px 0}
.toggle{display:flex;align-items:center;gap:8px;min-height:38px;cursor:pointer}
a{color:#8fc2ff}
/* Bottom navigation */
.bnav{position:fixed;bottom:0;left:0;right:0;z-index:90;background:rgba(11,19,34,.96);backdrop-filter:blur(8px);border-top:1px solid var(--line);display:flex;justify-content:space-around;padding:4px 4px calc(4px + env(safe-area-inset-bottom))}
.bnav button{flex:1;flex-direction:column;gap:2px;background:transparent;border:none;color:var(--muted);min-height:54px;padding:4px 2px;font-size:11px;font-weight:600;border-radius:10px}
.bnav button.active{color:var(--blue);background:rgba(76,157,255,.1)}
.bnav svg{width:21px;height:21px}
/* Now Playing */
.np-hero{display:flex;gap:14px;align-items:center}
.cover{width:88px;height:88px;border-radius:14px;object-fit:cover;background:#202f49;flex:none;border:1px solid var(--line)}
.cover-ph{width:88px;height:88px;border-radius:14px;background:linear-gradient(135deg,#1d2d4a,#0f1a2f);display:flex;align-items:center;justify-content:center;color:var(--blue);flex:none;border:1px solid var(--line)}
.np-meta{min-width:0;flex:1}
.np-title{font-weight:800;font-size:16px;overflow-wrap:anywhere;line-height:1.3}
.np-artist{color:var(--muted);font-size:13px;margin-top:2px;overflow-wrap:anywhere}
.np-badges{display:flex;gap:6px;flex-wrap:wrap;margin-top:6px}
.badge{display:inline-flex;align-items:center;gap:4px;font-size:11px;padding:2px 8px;border-radius:99px;background:#1a2942;border:1px solid var(--line);color:#c7d6f0;font-weight:600}
.badge.ok{background:#14362a;border-color:#2a7d5e;color:#8df0c4}
.badge.warn{background:#3a2c14;border-color:#8a6827;color:#ffd479}
.badge.err{background:#3b1a1f;border-color:#84333d;color:#ffadad}
.badge.info{background:#152c4a;border-color:#3466a3;color:#9ccbff}
.np-actions{display:grid;grid-template-columns:1fr 1fr;gap:8px;margin-top:12px}
.np-act{position:relative;display:flex;align-items:center;gap:9px;padding:10px 12px;border-radius:12px;background:#16243b;border:1px solid #30425f;min-height:48px;text-align:left;width:100%;font-size:13px;font-weight:600}
.np-act svg{width:24px;height:24px;flex:none}
.np-act .sub{display:block;font-size:11px;font-weight:400;color:var(--muted);white-space:nowrap;overflow:hidden;text-overflow:ellipsis;max-width:140px}
.np-act.saving{border-color:var(--blue);background:#142b47}
.np-act.saved{border-color:var(--green);background:#133327}
.np-act.locked{opacity:.72}
.np-act.error{border-color:var(--red);background:#3a1b20}
.count-dot{position:absolute;top:5px;right:7px;background:var(--blue);color:#06152b;font-size:10.5px;font-weight:800;padding:1px 6px;border-radius:99px;min-width:18px;text-align:center}
.dl-inline{display:none;align-items:center;gap:8px;margin-top:8px;padding:8px 10px;border-radius:10px;background:#0c1729;border:1px solid #2b4469}
.dl-inline.show{display:flex}
.pbar{flex:1;height:6px;background:#1e2e47;border-radius:99px;overflow:hidden}
.pbar>i{display:block;height:100%;background:var(--blue);width:0%;transition:width .2s}
.pbar.green>i{background:var(--green)}
.controls{display:flex;gap:8px;flex-wrap:wrap;margin-top:12px}
.controls button{flex:1;min-width:56px}
.list{display:grid;gap:7px;max-height:280px;overflow:auto}
.item{display:flex;justify-content:space-between;align-items:center;gap:8px;background:var(--panel2);border:1px solid var(--line);border-radius:11px;padding:9px 11px;min-height:46px}
.item span{overflow-wrap:anywhere}
/* Storage card */
.stor-top{display:flex;justify-content:space-between;align-items:flex-start;gap:10px;margin-bottom:10px}
.stor-nums{display:flex;gap:10px;flex-wrap:wrap;margin-top:8px;font-size:12px;color:var(--muted)}
.stor-nums b{color:var(--text)}
.stor-btns{display:flex;gap:8px;margin-top:10px;flex-wrap:wrap}
/* Chips & Breadcrumb */
.chips{display:flex;gap:7px;overflow-x:auto;padding:4px 0 6px;scrollbar-width:none}
.chips::-webkit-scrollbar{display:none}
.chip{min-height:36px;padding:6px 12px;border-radius:99px;background:#111d31;border:1px solid var(--line);color:var(--muted);font-size:12.5px;font-weight:600;flex:none}
.chip.active{background:var(--blue);border-color:var(--blue);color:#06152b}
.crumb{display:flex;align-items:center;gap:4px;overflow-x:auto;padding:4px 0;scrollbar-width:none;white-space:nowrap}
.crumb::-webkit-scrollbar{display:none}
.crumb button{min-height:36px;padding:4px 9px;background:#0e192b;border:1px solid var(--line);border-radius:8px;font-size:12.5px}
.crumb .sep{color:var(--muted);padding:0 2px}
/* File manager items */
.fm-list{display:grid;gap:6px}
.fm-list.grid{grid-template-columns:repeat(auto-fill,minmax(145px,1fr));gap:8px}
.fm-row{display:flex;align-items:center;gap:10px;background:var(--panel2);border:1px solid var(--line);border-radius:12px;padding:8px 10px;min-height:54px;cursor:pointer;user-select:none}
.fm-row.sel{border-color:var(--blue);background:#132642}
.fm-ico{width:38px;height:38px;border-radius:10px;background:#16243d;display:flex;align-items:center;justify-content:center;flex:none}
.fm-ico.dir{color:#f5b951}.fm-ico.audio{color:#4c9dff}.fm-ico.lrc{color:#44d49b}.fm-ico.temp{color:#f06a6a}.fm-ico.image{color:#b78eff}.fm-ico.text{color:#6ce2f0}.fm-ico.other{color:#9eabc1}
.fm-info{min-width:0;flex:1}
.fm-name{font-weight:600;font-size:13.5px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.fm-sub{font-size:11.5px;color:var(--muted);display:flex;gap:6px;align-items:center;flex-wrap:wrap;margin-top:1px}
.fm-chk{width:22px;height:22px;flex:none;display:none}
.selecting .fm-chk{display:block}
.fm-list.grid .fm-row{flex-direction:column;align-items:flex-start;padding:10px;position:relative;min-height:112px}
.fm-list.grid .fm-more{position:absolute;top:4px;right:4px}
.fm-list.grid .fm-name{white-space:normal;display:-webkit-box;-webkit-line-clamp:2;-webkit-box-orient:vertical;overflow:hidden;width:100%}
.fm-list.grid .fm-chk{position:absolute;top:8px;left:8px}
.fm-more{min-width:40px;min-height:40px;padding:0;background:transparent;border:none;color:var(--muted);flex:none}
.empty{text-align:center;padding:28px 16px;color:var(--muted)}
.empty svg{width:46px;height:46px;opacity:.45;margin-bottom:8px}
/* Sticky multi-select bar */
.mbar{position:fixed;bottom:62px;left:10px;right:10px;max-width:900px;margin:auto;z-index:95;background:#13233d;border:1px solid var(--blue);border-radius:14px;padding:8px 10px;display:none;align-items:center;justify-content:space-between;gap:6px;flex-wrap:wrap;box-shadow:0 8px 28px #0009}
.mbar.show{display:flex}
/* FAB */
.fab{position:fixed;right:16px;bottom:76px;z-index:94;width:54px;height:54px;border-radius:50%;background:var(--blue);border:none;color:#06152b;box-shadow:0 6px 22px rgba(76,157,255,.45);display:none}
.fab.show{display:flex}
/* Bottom sheets / Modals */
.mask{position:fixed;inset:0;background:rgba(3,7,16,.72);z-index:200;display:none;align-items:flex-end;justify-content:center;padding:0}
.mask.show{display:flex}
.sheet{background:#101a2d;border:1px solid var(--line);border-radius:20px 20px 0 0;width:100%;max-width:600px;max-height:86vh;display:flex;flex-direction:column;box-shadow:0 -10px 36px #000a;overflow:hidden}
.sheet-h{display:flex;align-items:center;justify-content:space-between;padding:13px 16px;border-bottom:1px solid var(--line);gap:8px}
.sheet-h b{font-size:15.5px}
.sheet-b{padding:14px 16px;overflow-y:auto;flex:1}
.sheet-f{padding:10px 16px calc(12px + env(safe-area-inset-bottom));border-top:1px solid var(--line);display:flex;gap:8px;justify-content:flex-end;flex-wrap:wrap}
.menu-item{display:flex;align-items:center;gap:12px;width:100%;justify-content:flex-start;min-height:48px;background:transparent;border:none;border-bottom:1px solid #1d2a40;border-radius:0;padding:10px 6px;font-size:14px}
.menu-item:last-child{border-bottom:none}
.menu-item.danger{color:#ff9999}
pre.preview{white-space:pre-wrap;word-break:break-word;background:#08101e;border:1px solid var(--line);border-radius:10px;padding:12px;font:12.5px/1.55 ui-monospace,monospace;max-height:58vh;overflow:auto;margin:0}
.up-item{background:#0c1525;border:1px solid var(--line);border-radius:10px;padding:9px 11px;margin-bottom:8px}
.field{margin-bottom:12px}.field label{display:block;font-size:12.5px;color:var(--muted);margin-bottom:5px;font-weight:600}.field input,.field select{width:100%}
.conflict-box{background:#342510;border:1px solid var(--amber);border-radius:12px;padding:10px 12px;margin-top:8px;display:none}
.conflict-box.show{display:block}
@media(min-width:680px){.mask{align-items:center;padding:16px}.sheet{border-radius:18px;max-height:84vh}}
</style></head><body>
<div class="toast" id="toast"></div>
<main class="wrap">
<header class="top">
  <div>
    <div class="brand"><svg viewBox="0 0 24 24" width="22" height="22" fill="none" stroke="var(--blue)" stroke-width="2"><path d="M9 18V5l12-2v13"/><circle cx="6" cy="18" r="3"/><circle cx="18" cy="16" r="3"/></svg>music DIY by khaidz</div>
    <div class="muted xs">ESP32-S3 Music Player · Offline UI</div>
  </div>
  <div class="status" id="status">Đang kết nối…</div>
</header>

<!-- TAB 1: NOW PLAYING -->
<section class="view active" id="v-play">
  <div class="card">
    <div class="np-hero">
      <div class="cover-ph" id="coverPh"><svg viewBox="0 0 24 24" width="36" height="36" fill="none" stroke="currentColor" stroke-width="1.8"><path d="M9 18V5l12-2v13"/><circle cx="6" cy="18" r="3"/><circle cx="18" cy="16" r="3"/></svg></div>
      <img class="cover" id="coverImage" alt="" style="display:none" onload="this.style.display='block';$('coverPh').style.display='none'" onerror="this.style.display='none';$('coverPh').style.display='flex'">
      <div class="np-meta">
        <div class="np-title" id="title">Chưa phát nhạc</div>
        <div class="np-artist" id="artist"></div>
        <div class="np-badges">
          <span class="badge" id="srcBadge">Dừng</span>
          <span class="badge info" id="lrcBadge" style="display:none">.lrc</span>
          <span class="badge" id="qBadge" style="display:none"></span>
        </div>
      </div>
    </div>

    <!-- 2 ICON BUTTONS ON NOW PLAYING: SAVE SD & SAVED MUSIC ON SD -->
    <div class="np-actions">
      <button type="button" class="np-act" id="btnSaveSd" onclick="onSaveSdClick()">
        <svg viewBox="0 0 24 24" fill="none" stroke="var(--blue)" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round">
          <path d="M6 2h9l5 5v13a2 2 0 0 1-2 2H6a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2z"/>
          <path d="M9 2v4M12 2v4M15 2v3" stroke-width="1.6"/>
          <path d="M12 10v7m0 0-3-3m3 3 3-3" stroke="var(--green)" stroke-width="2"/>
        </svg>
        <span style="min-width:0;flex:1"><span id="saveSdLbl">Lưu SD</span><span class="sub" id="saveSdSub">Chọn bài lưu về thẻ</span></span>
      </button>
      <button type="button" class="np-act" id="btnOpenSaved" onclick="openSavedSheet()">
        <svg viewBox="0 0 24 24" fill="none" stroke="var(--amber)" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round">
          <path d="M5 2h8l4 4v11a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2z"/>
          <path d="M8 2v4M11 2v4" stroke-width="1.6"/>
          <circle cx="18.5" cy="18.5" r="5" fill="#101a2d" stroke="var(--blue)" stroke-width="1.7"/>
          <path d="M19.5 16v3.7M19.5 16l2.1-.6" stroke="var(--blue)" stroke-width="1.6"/>
          <circle cx="18.1" cy="19.8" r="1.3" fill="var(--blue)" stroke="none"/>
        </svg>
        <span style="min-width:0;flex:1"><span>Nhạc đã lưu</span><span class="sub" id="savedSdSub">Mở danh sách trên SD</span></span>
        <span class="count-dot" id="sdTrackDot">0</span>
      </button>
    </div>

    <div class="dl-inline" id="dlInline">
      <div class="pbar"><i id="dlInlineBar"></i></div>
      <span class="xs" id="dlInlineTxt">0%</span>
      <button type="button" class="sm danger" onclick="cancelActiveDownload()">Hủy</button>
    </div>

    <div class="controls">
      <button type="button" onclick="cmd('previous')" title="Trước">⏮ Trước</button>
      <button type="button" class="primary" id="playButton" onclick="cmd('toggle')">▶ Phát</button>
      <button type="button" onclick="cmd('next')" title="Sau">Sau ⏭</button>
      <button type="button" onclick="cmd('stop')" title="Dừng">⏹ Dừng</button>
      <button type="button" id="muteButton" onclick="cmd('mute')">Tắt tiếng</button>
    </div>
    <div class="row" style="margin-top:10px">
      <label for="volume" class="small muted">Âm lượng <b id="volTxt" style="color:var(--text)">0</b></label>
      <input id="volume" type="range" min="0" max="14" oninput="$('volTxt').textContent=this.value" onchange="cmd('volume',{value:this.value})">
    </div>
  </div>

  <div class="card" id="queueCard" style="display:none">
    <h2><span>Hàng đợi phát tiếp</span><button type="button" class="sm danger" onclick="clearQueue()">Xóa hết</button></h2>
    <div class="list" id="queueList"></div>
  </div>
</section>

<!-- TAB 2: SD FILE MANAGER -->
<section class="view" id="v-sd">
  <div class="card">
    <div class="stor-top">
      <div>
        <div style="display:flex;align-items:center;gap:8px;flex-wrap:wrap">
          <b style="font-size:15.5px">Thẻ nhớ microSD</b>
          <span class="badge" id="storMount">Đang đọc…</span>
        </div>
        <div class="small muted" id="storSpace" style="margin-top:4px">—</div>
      </div>
      <button type="button" class="sm ico" onclick="loadSdStatus(true);loadSdDir(sdPath,true)" title="Làm mới">
        <svg viewBox="0 0 24 24" width="18" height="18" fill="none" stroke="currentColor" stroke-width="2"><path d="M21 12a9 9 0 1 1-2.64-6.36"/><path d="M21 3v6h-6"/></svg>
      </button>
    </div>
    <div class="pbar" style="height:8px"><i id="storBar"></i></div>
    <div class="stor-nums" id="storCounts"></div>
    <div class="stor-btns">
      <button type="button" class="sm" onclick="unmountSd()">Ngắt an toàn</button>
      <button type="button" class="sm green" onclick="remountSd()">Gắn lại SD</button>
      <button type="button" class="sm" onclick="cleanupTempSd()">Dọn tệp tạm</button>
      <button type="button" class="sm" onclick="cmd('rescan')">Quét lại nhạc</button>
    </div>
  </div>

  <div class="card">
    <div class="chips" id="fmChips">
      <button type="button" class="chip active" data-f="all" onclick="setFmFilter('all')">Tất cả</button>
      <button type="button" class="chip" data-f="audio" onclick="setFmFilter('audio')">Nhạc</button>
      <button type="button" class="chip" data-f="lrc" onclick="setFmFilter('lrc')">Lời (.lrc)</button>
      <button type="button" class="chip" data-f="dir" onclick="setFmFilter('dir')">Thư mục</button>
      <button type="button" class="chip" data-f="temp" onclick="setFmFilter('temp')">Tệp tạm</button>
      <button type="button" class="chip" data-f="other" onclick="setFmFilter('other')">Khác</button>
    </div>
    <div class="crumb" id="fmCrumb"></div>
    <div class="row" style="margin:6px 0 8px">
      <input id="fmSearch" placeholder="Tìm tên tệp…" oninput="debFmSearch()" style="min-width:110px">
      <select id="fmSort" onchange="loadSdDir(sdPath,true)" style="flex:0 0 auto;min-width:115px">
        <option value="name_asc">Tên A→Z</option>
        <option value="name_desc">Tên Z→A</option>
        <option value="size_desc">Lớn→Nhỏ</option>
        <option value="size_asc">Nhỏ→Lớn</option>
        <option value="type">Loại file</option>
        <option value="date_desc">Mới nhất</option>
      </select>
      <button type="button" class="ico" id="btnFmView" onclick="toggleFmView()" title="Danh sách / Lưới">
        <svg viewBox="0 0 24 24" width="18" height="18" fill="none" stroke="currentColor" stroke-width="2"><rect x="3" y="3" width="7" height="7"/><rect x="14" y="3" width="7" height="7"/><rect x="3" y="14" width="7" height="7"/><rect x="14" y="14" width="7" height="7"/></svg>
      </button>
      <button type="button" class="sm" id="btnFmSel" onclick="toggleSelectMode()">Chọn</button>
    </div>
    <div id="fmList" class="fm-list"></div>
    <div id="fmMore" style="text-align:center;margin-top:10px;display:none">
      <button type="button" onclick="loadMoreSd()">Tải thêm…</button>
    </div>
  </div>
</section>

<!-- TAB 3: SEARCH / ONLINE -->
<section class="view" id="v-search">
  <div class="card">
    <h2>Tìm nhạc trực tuyến</h2>
    <form class="row" action="/audius"><input name="q" placeholder="Tìm bài trên Audius"><button>Tìm & phát</button></form>
    <form class="row" action="/radio"><input name="q" placeholder="Tìm đài Radio Browser"><button>Tìm đài</button></form>
    <form class="row" action="/catalog"><input name="q" placeholder="Tìm Internet Archive"><button>Tìm nhạc tải về</button></form>
    <div class="controls"><a class="btn" href="/presets">Radio nhanh</a></div>
    <h3>Phát URL stream</h3>
    <form class="row" onsubmit="playUrl(event)"><input name="name" placeholder="Tên bài/đài" required><input name="url" type="url" placeholder="https://…/stream.mp3" required><button class="primary">Phát</button></form>
    <p class="muted xs">Mẹo: khi đang phát từ URL âm thanh trực tiếp (không phải HLS/.m3u8 hoặc live radio), bạn có thể quay lại tab Phát và bấm biểu tượng thẻ SD để lưu thủ công.</p>
  </div>
</section>

<!-- TAB 4: SETTINGS -->
<section class="view" id="v-set">
  <div class="card">
    <h2>Wi‑Fi</h2>
    <div class="muted small" id="wifiInfo"></div>
    <h3>Mạng đã lưu</h3>
    <div class="list" id="saved"></div>
    <div class="row">
      <button type="button" onclick="scanWifi()">Quét mạng</button>
      <button type="button" onclick="cmd('ap_on')">Bật hotspot</button>
      <button type="button" onclick="cmd('ap_off')">Tắt hotspot</button>
      <a class="btn" href="/wifi-qr">QR hotspot</a>
    </div>
    <div class="list" id="scanResults"></div>
    <h3>Kết nối thủ công</h3>
    <form class="row" onsubmit="connectWifi(event)"><input id="wifiSsid" name="ssid" placeholder="Tên Wi‑Fi (SSID)" required><input id="wifiPassword" name="password" type="password" placeholder="Mật khẩu"><button class="primary">Kết nối & khởi động lại</button></form>
  </div>
  <div class="card">
    <h2>Màn hình & lyric</h2>
    <div class="row"><label for="theme">Theme</label><select id="theme" onchange="cmd('theme',{value:this.value})"><option value="0">Midnight</option><option value="1">Light</option><option value="2">Ocean</option></select></div>
    <div class="row"><label for="brightness">Độ sáng</label><input id="brightness" type="range" min="5" max="100" onchange="cmd('brightness',{value:this.value})"></div>
    <label class="toggle"><input id="coverToggle" type="checkbox" onchange="cmd('cover',{value:this.checked?1:0})"> Hiện ảnh bìa</label>
    <div class="divider"></div>
    <label class="toggle"><input id="lyricsToggle" type="checkbox" onchange="cmd('lyrics',{value:this.checked?1:0})"> Lyric tự hiện sau 15 giây</label>
    <div class="row"><label for="scale">Cỡ chữ</label><select id="scale" onchange="cmd('scale',{value:this.value})"><option value="1">Nhỏ</option><option value="2">Vừa</option><option value="3">Lớn</option></select><label for="align">Căn lề</label><select id="align" onchange="cmd('align',{value:this.value})"><option value="0">Trái</option><option value="1">Giữa</option></select></div>
    <div class="row"><label for="lyrColor">Màu chữ</label><select id="lyrColor" onchange="cmd('lyrcolor',{value:this.value})"><option value="0">Trắng</option><option value="1">Vàng</option><option value="2">Xanh cyan</option><option value="3">Hồng</option></select><label for="layout">Bố cục</label><select id="layout" onchange="cmd('layout',{value:this.value})"><option value="0">5 dòng</option><option value="1">Dòng hiện tại</option></select></div>
    <label class="toggle"><input id="scroll" type="checkbox" onchange="cmd('scroll',{value:this.checked?1:0})"> Chạy chữ dài</label>
    <div class="row"><label for="offset">Lệch lyric (ms)</label><input id="offset" type="number" step="50" onchange="cmd('offset',{value:this.value})"></div>
  </div>
</section>
</main>

<!-- Multi-select sticky bottom bar -->
<div class="mbar" id="mbar">
  <span class="small" id="mbarCnt">0 mục</span>
  <div style="display:flex;gap:6px;flex-wrap:wrap">
    <button type="button" class="sm" onclick="selAllFm()">Chọn hết</button>
    <button type="button" class="sm" onclick="clearSelFm()">Bỏ chọn</button>
    <button type="button" class="sm" onclick="batchMove()">Di chuyển</button>
    <button type="button" class="sm danger" onclick="batchDelete()">Xóa</button>
  </div>
</div>

<!-- FAB (+) in SD Manager -->
<button type="button" class="fab" id="fabAdd" onclick="openFabMenu()" aria-label="Thao tác SD">
  <svg viewBox="0 0 24 24" width="26" height="26" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round"><path d="M12 5v14M5 12h14"/></svg>
</button>

<!-- Bottom Navigation -->
<nav class="bnav">
  <button type="button" class="active" data-t="play" onclick="switchTab('play')">
    <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><circle cx="12" cy="12" r="9"/><path d="M10 8.5l5.5 3.5-5.5 3.5z" fill="currentColor" stroke="none"/></svg>Phát
  </button>
  <button type="button" data-t="sd" onclick="switchTab('sd')">
    <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><path d="M6 2h9l5 5v13a2 2 0 0 1-2 2H6a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2z"/><path d="M9 2v4M12 2v4M15 2v3"/></svg>Quản lý SD
  </button>
  <button type="button" data-t="search" onclick="switchTab('search')">
    <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><circle cx="11" cy="11" r="7"/><path d="M20 20l-3.5-3.5"/></svg>Tìm nhạc
  </button>
  <button type="button" data-t="set" onclick="switchTab('set')">
    <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><circle cx="12" cy="12" r="3"/><path d="M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 1 1-2.83 2.83l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 1 1-4 0v-.09a1.65 1.65 0 0 0-1-1.51 1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 1 1-2.83-2.83l.06-.06a1.65 1.65 0 0 0 .33-1.82 1.65 1.65 0 0 0-1.51-1H3a2 2 0 1 1 0-4h.09a1.65 1.65 0 0 0 1.51-1 1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 1 1 2.83-2.83l.06.06a1.65 1.65 0 0 0 1.82.33h.09A1.65 1.65 0 0 0 10 3.09V3a2 2 0 1 1 4 0v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 1 1 2.83 2.83l-.06.06a1.65 1.65 0 0 0-.33 1.82v.09a1.65 1.65 0 0 0 1.51 1H21a2 2 0 1 1 0 4h-.09a1.65 1.65 0 0 0-1.51 1z"/></svg>Cài đặt
  </button>
</nav>

<!-- SHEET: SAVE TO SD (PART 1) -->
<div class="mask" id="mSave" onclick="if(event.target===this)closeModal('mSave')">
  <div class="sheet">
    <div class="sheet-h"><b>Lưu bài về thẻ SD</b><button type="button" class="sm ghost" onclick="closeModal('mSave')">Đóng</button></div>
    <div class="sheet-b">
      <div class="field">
        <label>Nguồn lưu</label>
        <select id="svSrc" onchange="onSaveSrcChange()"></select>
      </div>
      <div class="field" id="svUrlBox">
        <label>URL tệp âm thanh (HTTP/HTTPS)</label>
        <input id="svUrl" type="url" placeholder="https://.../bai-hat.mp3" oninput="guessExtFromUrl()">
      </div>
      <div class="field">
        <label>Tên tệp (tự lọc ký tự cấm FAT32)</label>
        <input id="svName" placeholder="ten-bai-hat.mp3" oninput="hideConflict()">
        <div class="xs muted" style="margin-top:3px">Đuôi hỗ trợ: .mp3, .m4a, .wav, .flac, .ogg</div>
      </div>
      <div class="field">
        <label>Thư mục đích trên SD</label>
        <select id="svDir" onchange="hideConflict()"></select>
        <div class="row" style="margin-top:6px">
          <input id="svNewDir" placeholder="Tên thư mục mới (tùy chọn)" style="min-height:36px">
          <button type="button" class="sm" onclick="quickCreateDir()">+ Tạo</button>
        </div>
      </div>
      <label class="toggle"><input type="checkbox" id="svLrc"> Lưu kèm lời bài hát .lrc (nếu có)</label>
      <div class="conflict-box" id="svConflict">
        <div class="small" style="color:#ffd479;font-weight:700" id="svConflictTxt">Tệp đã tồn tại!</div>
        <div class="row" style="margin-top:8px;margin-bottom:0">
          <button type="button" class="sm" onclick="hideConflict()">Hủy</button>
          <button type="button" class="sm green" onclick="confirmSaveSd('rename')">Đổi tên (_1, _2…)</button>
          <button type="button" class="sm danger" onclick="confirmSaveSd('overwrite')">Ghi đè</button>
        </div>
      </div>
      <div class="dl-inline" id="svProg" style="margin-top:10px">
        <div class="pbar"><i id="svProgBar"></i></div>
        <span class="xs" id="svProgTxt">0%</span>
        <button type="button" class="sm danger" onclick="cancelActiveDownload()">Hủy</button>
      </div>
    </div>
    <div class="sheet-f">
      <button type="button" onclick="closeModal('mSave')">Đóng</button>
      <button type="button" class="primary" id="svGoBtn" onclick="confirmSaveSd('check')">Lưu vào SD</button>
    </div>
  </div>
</div>

<!-- SHEET: SAVED MUSIC ON SD (PART 2) -->
<div class="mask" id="mSaved" onclick="if(event.target===this)closeModal('mSaved')">
  <div class="sheet" style="max-height:88vh">
    <div class="sheet-h">
      <b>Nhạc đã lưu trên SD <span class="badge info" id="svCount">0</span></b>
      <div style="display:flex;gap:6px">
        <button type="button" class="sm" onclick="rescanSaved()">↻ Quét lại</button>
        <button type="button" class="sm ghost" onclick="closeModal('mSaved')">Đóng</button>
      </div>
    </div>
    <div class="sheet-b">
      <input id="libSearch" placeholder="Tìm nhanh theo tên bài…" oninput="debLibSearch()" style="width:100%;margin-bottom:6px">
      <div class="chips" id="libDirs"></div>
      <div id="libList" class="fm-list" style="margin-top:6px"></div>
    </div>
  </div>
</div>

<!-- SHEET: CONTEXT / FAB MENU -->
<div class="mask" id="mMenu" onclick="if(event.target===this)closeModal('mMenu')">
  <div class="sheet">
    <div class="sheet-h"><b id="mMenuTitle">Tùy chọn</b><button type="button" class="sm ghost" onclick="closeModal('mMenu')">Đóng</button></div>
    <div class="sheet-b" id="mMenuBody" style="padding:4px 14px 10px"></div>
  </div>
</div>

<!-- SHEET: FOLDER PICKER (MOVE / COPY) -->
<div class="mask" id="mPick" onclick="if(event.target===this)closeModal('mPick')">
  <div class="sheet">
    <div class="sheet-h"><b id="mPickTitle">Chọn thư mục đích</b><button type="button" class="sm ghost" onclick="closeModal('mPick')">Đóng</button></div>
    <div class="sheet-b"><div id="mPickList" class="fm-list"></div></div>
    <div class="sheet-f">
      <button type="button" onclick="closeModal('mPick')">Hủy</button>
      <button type="button" class="primary" id="mPickOk">Chọn thư mục này</button>
    </div>
  </div>
</div>

<!-- SHEET: PREVIEW (.lrc / .txt) & INFO -->
<div class="mask" id="mPrev" onclick="if(event.target===this)closeModal('mPrev')">
  <div class="sheet">
    <div class="sheet-h"><b id="mPrevTitle">Xem trước</b><button type="button" class="sm ghost" onclick="closeModal('mPrev')">Đóng</button></div>
    <div class="sheet-b" id="mPrevBody"></div>
  </div>
</div>

<!-- SHEET: UPLOAD MULTI-FILE -->
<div class="mask" id="mUp" onclick="if(event.target===this)closeModal('mUp')">
  <div class="sheet">
    <div class="sheet-h"><b>Tải tệp lên SD</b><button type="button" class="sm ghost" onclick="closeModal('mUp')">Đóng</button></div>
    <div class="sheet-b">
      <div class="small muted" style="margin-bottom:8px">Đích: <b id="upDirLbl" style="color:var(--text)">/</b></div>
      <input type="file" id="upInput" multiple accept=".mp3,.wav,.flac,.m4a,.ogg,.lrc,.jpg,.jpeg,.txt" style="width:100%" onchange="queueUploads(this.files)">
      <div id="upList" style="margin-top:10px"></div>
    </div>
    <div class="sheet-f">
      <button type="button" class="sm danger" id="upCancelBtn" onclick="cancelUploads()" style="display:none">Hủy tải lên</button>
      <button type="button" onclick="closeModal('mUp')">Đóng</button>
    </div>
  </div>
</div>

<script>
const $=id=>document.getElementById(id);
let busy=false,lastState=null,lastCover='',savedSig='',tracksVersion=-1,tracksCount=-1;
let found=[],sdPath='/',sdFilter='all',sdOffset=0,sdItems=[],sdHasMore=false,sdGrid=false,sdSelecting=false,sdSel=new Set(),sdDirsCache=['/'];
let libDir='',libTracks=[],libTimer=null,fmTimer=null,dlPollTimer=null,activeTab='play';
let pickDir='/',pickCb=null,upXhr=null,upAbort=false,sessionSources=[];

const ICONS={
  dir:'<svg viewBox="0 0 24 24" width="22" height="22" fill="currentColor"><path d="M3 6a2 2 0 0 1 2-2h4.2l2 2H19a2 2 0 0 1 2 2v10a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V6z"/></svg>',
  audio:'<svg viewBox="0 0 24 24" width="22" height="22" fill="none" stroke="currentColor" stroke-width="2"><path d="M9 18V5l12-2v13"/><circle cx="6" cy="18" r="3"/><circle cx="18" cy="16" r="3"/></svg>',
  lrc:'<svg viewBox="0 0 24 24" width="22" height="22" fill="none" stroke="currentColor" stroke-width="2"><path d="M4 6h16M4 12h10M4 18h13"/></svg>',
  temp:'<svg viewBox="0 0 24 24" width="22" height="22" fill="none" stroke="currentColor" stroke-width="2"><path d="M12 9v4M12 17h.01"/><path d="M10.3 3.9L1.8 18a2 2 0 0 0 1.7 3h17a2 2 0 0 0 1.7-3L13.7 3.9a2 2 0 0 0-3.4 0z"/></svg>',
  image:'<svg viewBox="0 0 24 24" width="22" height="22" fill="none" stroke="currentColor" stroke-width="2"><rect x="3" y="3" width="18" height="18" rx="2"/><circle cx="8.5" cy="8.5" r="1.5"/><path d="M21 15l-5-5L5 21"/></svg>',
  text:'<svg viewBox="0 0 24 24" width="22" height="22" fill="none" stroke="currentColor" stroke-width="2"><path d="M14 2H6a2 2 0 0 0-2 2v16a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2V8z"/><path d="M14 2v6h6M8 13h8M8 17h6"/></svg>',
  other:'<svg viewBox="0 0 24 24" width="22" height="22" fill="none" stroke="currentColor" stroke-width="2"><path d="M14 2H6a2 2 0 0 0-2 2v16a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2V8z"/><path d="M14 2v6h6"/></svg>',
  dots:'<svg viewBox="0 0 24 24" width="20" height="20" fill="currentColor"><circle cx="12" cy="5" r="1.8"/><circle cx="12" cy="12" r="1.8"/><circle cx="12" cy="19" r="1.8"/></svg>'
};

function esc(s){return String(s??'').replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]))}
function toast(t,kind=''){const el=$('toast');el.className='toast'+(kind?' '+kind:'');el.textContent=t;el.style.display='block';clearTimeout(toast._t);toast._t=setTimeout(()=>el.style.display='none',3600)}
function fmtBytes(b){b=Number(b)||0;if(b<1024)return b+' B';if(b<1048576)return (b/1024).toFixed(1)+' KB';if(b<1073741824)return (b/1048576).toFixed(1)+' MB';return (b/1073741824).toFixed(2)+' GB'}
function sanitizeFat(s){return String(s||'').replace(/[\\\/:*?"<>|\x00-\x1f\x7f]/g,'-').replace(/\s+/g,' ').trim().replace(/^\.+/,'').replace(/[. ]+$/,'')}
function openModal(id){$(id).classList.add('show')}
function closeModal(id){$(id).classList.remove('show')}
async function post(path,data={}){let r=await fetch(path,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams(data)});let txt=await r.text();if(!r.ok)throw new Error(txt||('HTTP '+r.status));return txt}
async function postJson(path,data={}){let t=await post(path,data);try{return JSON.parse(t)}catch{return {ok:true}}}
function setVal(id,v){let el=$(id);if(el&&document.activeElement!==el)el.value=v}
function setChk(id,v){let el=$(id);if(el&&document.activeElement!==el)el.checked=!!v}

function switchTab(t){
  activeTab=t;
  document.querySelectorAll('.view').forEach(el=>el.classList.remove('active'));
  $('v-'+t).classList.add('active');
  document.querySelectorAll('.bnav button').forEach(b=>b.classList.toggle('active',b.dataset.t===t));
  $('fabAdd').classList.toggle('show',t==='sd');
  if(t!=='sd'&&sdSelecting)toggleSelectMode(false);
  if(t==='sd'){loadSdStatus(false);loadSdDir(sdPath,true)}
}

async function cmd(action,data={}){
  try{
    await post('/api/control',{action,...data});
    if(action==='wifi'||action==='saved_wifi')toast('Đang kết nối Wi‑Fi…');
    else if(action==='ap_off')toast('Đã tắt hotspot');
    else if(action==='rescan')toast('Đang quét lại thẻ SD…');
    else toast('Đã cập nhật','ok');
    if(action==='ap_off')await new Promise(r=>setTimeout(r,400));
    await refresh(true);
    if(activeTab==='sd'&&action==='rescan')setTimeout(()=>{loadSdStatus(true);loadSdDir(sdPath,true)},900);
  }catch(e){toast('Lỗi: '+e.message,'err')}
}

async function refresh(force=false){
  if(busy&&!force)return;
  busy=true;
  try{
    let s=await (await fetch('/api/state')).json();
    lastState=s;
    $('status').innerHTML=(s.wifiConnected?`Wi‑Fi ${s.rssi} dBm`:'AP offline')+` · Pin ${s.batteryPercent}%<br>${esc(s.time)}`;
    $('wifiInfo').textContent=`${s.wifiConnected?'Đang kết nối: '+s.ssid:'Chưa kết nối'} · Hotspot ${s.ap?'đang bật':'đang tắt'} (${s.apName})`;
    $('title').textContent=s.title||'Chưa phát nhạc';
    $('artist').textContent=s.artist||'';
    const sb=$('srcBadge');
    if(s.playing){sb.textContent=(s.radio?'Radio · ':'SD · ')+(s.paused?'Tạm dừng':'Đang phát');sb.className='badge ok'}
    else{sb.textContent=s.sd?'Sẵn sàng':'Chưa gắn SD';sb.className='badge'+(s.sd?'':' warn')}
    $('lrcBadge').style.display=s.hasLyrics?'inline-flex':'none';
    const qb=$('qBadge');
    if(s.queueCount>0){qb.style.display='inline-flex';qb.textContent='Hàng đợi: '+s.queueCount;loadQueue()}else{qb.style.display='none';$('queueCard').style.display='none'}
    $('sdTrackDot').textContent=s.trackCount||0;
    $('savedSdSub').textContent=s.sd?`${s.trackCount} bài trên thẻ`:'Chưa gắn thẻ SD';
    updateSaveBtn(s);

    const cover=$('coverImage');
    if(!s.cover||s.radio||!s.sd||s.downloading){cover.style.display='none';cover.removeAttribute('src');$('coverPh').style.display='flex';lastCover=''}
    else{
      let ck=(s.libraryVersion??'')+'|'+(s.coverVersion??'')+'|'+(s.trackIndex??'')+'|'+(s.playing?1:0)+'|'+(s.title||'')+'|'+(s.artist||'');
      if(ck!==lastCover){lastCover=ck;cover.style.display='none';cover.src='/cover?t='+Date.now()}
    }
    $('playButton').textContent=s.paused?'▶ Tiếp tục':(s.playing?'⏸ Tạm dừng':'▶ Phát');
    $('muteButton').textContent=s.muted?'Bật tiếng':'Tắt tiếng';
    const vol=$('volume');vol.max=s.volumeMax;if(document.activeElement!==vol){vol.value=s.volume;$('volTxt').textContent=s.volume}
    if(s.libraryVersion!==tracksVersion||s.trackCount!==tracksCount){
      tracksVersion=s.libraryVersion;tracksCount=s.trackCount;
      if($('mSaved').classList.contains('show'))loadLibrary();
    }
    setVal('theme',s.theme);setVal('scale',s.scale);setVal('align',s.align);setVal('lyrColor',s.lyrColor);setVal('layout',s.layout);setVal('offset',s.offset);
    let br=$('brightness');if(document.activeElement!==br)br.value=s.brightness;
    setChk('coverToggle',s.cover);setChk('lyricsToggle',s.lyrics);setChk('scroll',s.scroll);
    let ssig=(s.saved||[]).map(w=>w.index+':'+w.ssid+(w.current?'*':'')).join('\n');
    if(ssig!==savedSig){
      savedSig=ssig;
      $('saved').innerHTML=(s.saved||[]).map(w=>`<div class="item"><span>${esc(w.ssid)}${w.current?' · đang dùng':''}</span><span style="display:flex;gap:6px"><button class="sm" onclick="cmd('saved_wifi',{index:${w.index}})">Kết nối</button><button class="sm danger" onclick="cmd('saved_wifi_delete',{index:${w.index}})">Xóa</button></span></div>`).join('')||'<div class="muted small">Chưa lưu Wi‑Fi</div>';
    }
    if(s.downloading&&!dlPollTimer)startDlPoll();
  }catch(e){$('status').textContent='Mất kết nối ESP32'}
  finally{busy=false}
}

function updateSaveBtn(s){
  const btn=$('btnSaveSd'),lbl=$('saveSdLbl'),sub=$('saveSdSub'),inl=$('dlInline'),bar=$('dlInlineBar'),txt=$('dlInlineTxt');
  btn.className='np-act';
  if(s.downloading||s.dlState===1||s.dlState===2){
    btn.classList.add('saving');
    let pct=s.dlPercent>=0?s.dlPercent:0;
    lbl.textContent=s.dlPercent>=0?`Đang lưu ${pct}%`:'Đang lưu…';
    sub.textContent=fmtBytes(s.dlBytes||0)+(s.dlTotal?' / '+fmtBytes(s.dlTotal):'');
    inl.classList.add('show');bar.style.width=(s.dlPercent>=0?pct:35)+'%';txt.textContent=s.dlPercent>=0?pct+'%':'…';
    return;
  }
  inl.classList.remove('show');
  if(s.dlState===3){btn.classList.add('saved');lbl.textContent='Đã lưu';sub.textContent=(s.dlMsg||'Hoàn tất');return}
  if(s.dlState===4){btn.classList.add('error');lbl.textContent='Lỗi lưu SD';sub.textContent=s.dlMsg||'Thất bại';return}
  if(s.saveCapable==='on_sd'){btn.classList.add('locked');lbl.textContent='Đã có trên SD';sub.textContent='Khóa tải trùng';return}
  if(s.saveCapable==='hls'||s.saveCapable==='live_radio'){btn.classList.add('locked');lbl.textContent='Không hỗ trợ';sub.textContent=s.saveCapable==='hls'?'Luồng HLS/.m3u8':'Radio trực tiếp';return}
  lbl.textContent='Lưu SD';sub.textContent=s.saveCapable==='ok'?'Lưu bài đang phát':'Lưu từ URL HTTP';
}

/* ---------- PART 1: SAVE TO SD ---------- */
async function onSaveSdClick(){
  const s=lastState;
  if(!s)return;
  if(s.downloading){openModal('mSave');return}
  if(s.saveCapable==='on_sd'){toast('Bài đang phát đã nằm sẵn trên thẻ SD','ok');return}
  if(s.saveCapable==='hls'||s.saveCapable==='live_radio'){toast(s.saveReason||'Nguồn này không hỗ trợ tải trực tiếp','err');return}
  hideConflict();
  const srcSel=$('svSrc');
  let opts='';
  if(s.streamUrl&&s.saveCapable==='ok')opts+=`<option value="current">Đang phát: ${esc(s.title||'Stream')}</option>`;
  sessionSources.forEach((it,i)=>{opts+=`<option value="s:${i}">${esc(it.name)}</option>`});
  opts+='<option value="manual">Nhập URL HTTP/HTTPS khác…</option>';
  srcSel.innerHTML=opts;
  $('svLrc').checked=!!s.hasLyrics;
  $('svLrc').disabled=!s.hasLyrics;
  await loadSdDirsSelect();
  onSaveSrcChange();
  openModal('mSave');
}
async function loadSdDirsSelect(){
  try{
    let r=await fetch('/api/sd/dirs');
    if(r.ok){let d=await r.json();sdDirsCache=d.dirs||['/']}
  }catch{}
  $('svDir').innerHTML=sdDirsCache.map(p=>`<option value="${esc(p)}">${esc(p==='/'?'/ (Thư mục gốc)':p)}</option>`).join('');
}
function onSaveSrcChange(){
  const v=$('svSrc').value;
  hideConflict();
  if(v==='current'&&lastState){
    $('svUrl').value=lastState.streamUrl||'';
    let raw=(lastState.artist?lastState.artist+' - ':'')+(lastState.title||'bai-hat');
    let ext=detectExt($('svUrl').value)||'.mp3';
    $('svName').value=sanitizeFat(raw).slice(0,90)+ext;
  }else if(v.startsWith('s:')){
    let it=sessionSources[Number(v.slice(2))];
    if(it){$('svUrl').value=it.url;let ext=detectExt(it.url)||'.mp3';$('svName').value=sanitizeFat(it.name).slice(0,90)+ext}
  }else{
    $('svUrl').value='';$('svName').value='';
  }
}
function detectExt(u){
  let p=String(u||'').toLowerCase().split('?')[0].split('#')[0];
  for(let e of ['.mp3','.m4a','.wav','.flac','.ogg'])if(p.endsWith(e))return e;
  return '';
}
function guessExtFromUrl(){
  let e=detectExt($('svUrl').value);
  if(e&&$('svName').value&&!detectExt($('svName').value))$('svName').value=sanitizeFat($('svName').value)+e;
}
function hideConflict(){$('svConflict').classList.remove('show')}
async function quickCreateDir(){
  let name=sanitizeFat($('svNewDir').value);
  if(!name){toast('Nhập tên thư mục mới','err');return}
  let parent=$('svDir').value||'/';
  try{
    let d=await postJson('/api/sd/mkdir',{parent,name});
    $('svNewDir').value='';
    await loadSdDirsSelect();
    $('svDir').value=d.path;
    toast('Đã tạo thư mục '+d.path,'ok');
  }catch(e){toast('Lỗi tạo thư mục: '+e.message,'err')}
}
async function confirmSaveSd(mode){
  const url=$('svUrl').value.trim();
  const dir=$('svDir').value||'/';
  let rawName=$('svName').value.trim();
  if(!url||(!url.startsWith('http://')&&!url.startsWith('https://'))){toast('Vui lòng nhập URL HTTP/HTTPS hợp lệ','err');return}
  let ext=detectExt(rawName)||detectExt(url)||'.mp3';
  let stem=rawName.toLowerCase().endsWith(ext)?rawName.slice(0,-ext.length):rawName;
  stem=sanitizeFat(stem)||'bai-hat';
  const name=stem.slice(0,96-ext.length)+ext;
  $('svName').value=name;
  const fullPath=(dir==='/'?'':dir)+'/'+name;
  if(mode==='check'){
    try{
      let cr=await fetch('/api/sd/check?path='+encodeURIComponent(fullPath));
      if(cr.ok){
        let c=await cr.json();
        if(c.exists){
          $('svConflictTxt').textContent=`Tệp "${name}" đã tồn tại tại ${dir}. Gợi ý đổi tên: ${c.suggestedName||name}`;
          $('svConflict').classList.add('show');
          return;
        }
      }
    }catch{}
    mode='cancel';
  }
  hideConflict();
  try{
    let r=await fetch('/api/download',{
      method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},
      body:new URLSearchParams({url,name,dir,conflict:mode,saveLrc:$('svLrc').checked?'1':'0'})
    });
    if(r.status===409){
      let j=await r.json().catch(()=>null);
      if(j&&j.conflict){$('svConflictTxt').textContent=`Tệp đã tồn tại! Gợi ý: ${j.suggested}`;$('svConflict').classList.add('show');return}
    }
    if(!r.ok)throw new Error(await r.text());
    $('svProg').classList.add('show');
    $('svProgBar').style.width='0%';$('svProgTxt').textContent='0%';
    $('svGoBtn').disabled=true;
    toast('Đã bắt đầu lưu về thẻ SD…');
    startDlPoll();
  }catch(e){toast('Lỗi: '+e.message,'err')}
}
function startDlPoll(){
  if(dlPollTimer)clearInterval(dlPollTimer);
  dlPollTimer=setInterval(async()=>{
    try{
      let d=await (await fetch('/api/download/status')).json();
      let pct=d.percent>=0?d.percent:0;
      $('svProgBar').style.width=(d.percent>=0?pct:35)+'%';
      $('svProgTxt').textContent=d.percent>=0?pct+'%':fmtBytes(d.bytes||0);
      $('dlInlineBar').style.width=(d.percent>=0?pct:35)+'%';
      $('dlInlineTxt').textContent=d.percent>=0?pct+'%':'…';
      if(d.busy){$('dlInline').classList.add('show');$('svProg').classList.add('show');$('svGoBtn').disabled=true;return}
      clearInterval(dlPollTimer);dlPollTimer=null;
      $('svProg').classList.remove('show');$('svGoBtn').disabled=false;
      if(d.state==='done'){toast(d.message||'Đã lưu vào SD','ok');closeModal('mSave')}
      else if(d.state==='cancelled')toast('Đã hủy lưu tệp');
      else if(d.state==='error')toast('Lỗi: '+(d.message||'Tải thất bại'),'err');
      await refresh(true);
      if(activeTab==='sd'){loadSdStatus(true);loadSdDir(sdPath,true)}
    }catch{}
  },700);
}
async function cancelActiveDownload(){
  try{await post('/api/download/cancel');toast('Đang hủy tải xuống…')}catch(e){toast(e.message,'err')}
}

/* ---------- PART 2: SAVED MUSIC SHEET ---------- */
async function openSavedSheet(){
  openModal('mSaved');
  libDir='';
  await loadLibrary();
}
function debLibSearch(){clearTimeout(libTimer);libTimer=setTimeout(()=>loadLibrary(),220)}
async function rescanSaved(){await cmd('rescan');setTimeout(()=>loadLibrary(),800)}
async function loadLibrary(){
  const q=$('libSearch').value.trim();
  const box=$('libList');
  try{
    let r=await fetch(`/api/sd/library?q=${encodeURIComponent(q)}&dir=${encodeURIComponent(libDir)}&limit=50`);
    let d=await r.json();
    $('svCount').textContent=d.total||0;
    if(!d.mounted){
      box.innerHTML=`<div class="empty">${ICCONS_SD_EMPTY()}<div style="font-weight:700;margin-bottom:6px">Chưa gắn thẻ SD</div><div class="small" style="margin-bottom:12px">Kiểm tra khe cắm microSD rồi bấm Gắn lại.</div><button class="green" onclick="remountSd().then(()=>loadLibrary())">Gắn lại SD</button></div>`;
      $('libDirs').innerHTML='';return;
    }
    libTracks=d.tracks||[];
    if(!libDir){
      let dirs=[...new Set(libTracks.map(t=>t.dir))].sort();
      $('libDirs').innerHTML=`<button class="chip ${!libDir?'active':''}" onclick="libDir='';loadLibrary()">Tất cả</button>`+dirs.map(p=>`<button class="chip" onclick="libDir='${esc(p).replace(/'/g,"\\'")}';loadLibrary()">${esc(p==='/'?'Gốc /':p)}</button>`).join('');
    }else{
      $('libDirs').innerHTML=`<button class="chip" onclick="libDir='';loadLibrary()">Tất cả</button><button class="chip active">${esc(libDir)}</button>`;
    }
    if(!libTracks.length){
      box.innerHTML=`<div class="empty"><div style="font-weight:700;margin-bottom:4px">Chưa có bài nhạc nào</div><div class="small">Hãy lưu thủ công từ Now Playing hoặc tải tệp lên trong tab Quản lý SD.</div></div>`;
      return;
    }
    box.innerHTML=libTracks.map(t=>`<div class="fm-row" onclick="cmd('play',{index:${t.index}})">
      <div class="fm-ico audio">${ICONS.audio}</div>
      <div class="fm-info">
        <div class="fm-name">${esc(t.name)}</div>
        <div class="fm-sub"><span>${esc(t.dir)}</span><span>${fmtBytes(t.size)}</span>${t.hasLrc?'<span class="badge ok">.lrc</span>':''}</div>
      </div>
      <button type="button" class="sm ico ghost" onclick="event.stopPropagation();openLibMenu(${t.index})" aria-label="Tùy chọn">${ICONS.dots}</button>
    </div>`).join('');
  }catch(e){box.innerHTML='<div class="empty">Không đọc được danh sách nhạc</div>'}
}
function ICCONS_SD_EMPTY(){return '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.6"><path d="M6 2h9l5 5v13a2 2 0 0 1-2 2H6a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2z"/><path d="M9 12l6 6M15 12l-6 6"/></svg>'}
function openLibMenu(idx){
  const t=libTracks.find(x=>x.index===idx);if(!t)return;
  $('mMenuTitle').textContent=t.name;
  $('mMenuBody').innerHTML=`
    <button class="menu-item" onclick="closeModal('mMenu');cmd('play',{index:${t.index}})">▶ Phát ngay</button>
    <button class="menu-item" onclick="closeModal('mMenu');queueAction('next',{index:${t.index}})">⏭ Phát tiếp (hàng đợi)</button>
    <button class="menu-item" onclick="closeModal('mMenu');queueAction('add',{index:${t.index}})">＋ Thêm vào hàng đợi</button>
    <button class="menu-item" onclick="closeModal('mMenu');closeModal('mSaved');jumpToFolder('${esc(t.dir).replace(/'/g,"\\'")}')">📁 Mở thư mục trong Quản lý SD</button>
    <button class="menu-item danger" onclick="closeModal('mMenu');confirmDelete('${esc(t.path).replace(/'/g,"\\'")}',false,${t.hasLrc?'true':'false'},true)">🗑 Xóa bài này</button>`;
  openModal('mMenu');
}
async function queueAction(kind,data){
  try{let d=await postJson('/api/queue/'+kind,data);toast(kind==='next'?'Đã xếp phát tiếp':'Đã thêm vào hàng đợi ('+d.count+')','ok');await refresh(true)}catch(e){toast('Lỗi: '+e.message,'err')}
}
async function loadQueue(){
  try{
    let d=await (await fetch('/api/queue')).json();
    if(!d.count){$('queueCard').style.display='none';return}
    $('queueCard').style.display='block';
    $('queueList').innerHTML=(d.items||[]).map((it,i)=>`<div class="item"><span>${i+1}. ${esc(it.name)}</span></div>`).join('');
  }catch{}
}
async function clearQueue(){try{await post('/api/queue/clear');toast('Đã xóa hàng đợi');refresh(true)}catch(e){toast(e.message,'err')}}
function jumpToFolder(dir){sdPath=dir||'/';sdFilter='all';switchTab('sd')}

/* ---------- PART 3: SD FILE MANAGER ---------- */
async function loadSdStatus(force=false){
  try{
    let r=await fetch('/api/sd/status'+(force?'?refresh=1':''));
    let d=await r.json();
    if(!r.ok)throw new Error(d.error||'Lỗi');
    const mb=$('storMount');
    if(d.mounted){
      mb.textContent='Đã gắn';mb.className='badge ok';
      let pct=d.totalBytes>0?Math.min(100,Math.round(d.usedBytes*100/d.totalBytes)):0;
      $('storBar').style.width=pct+'%';
      $('storBar').style.background=pct>90?'var(--red)':pct>75?'var(--amber)':'var(--blue)';
      $('storSpace').textContent=`Đã dùng ${fmtBytes(d.usedBytes)} / ${fmtBytes(d.totalBytes)} (${pct}%) · Còn trống ${fmtBytes(d.freeBytes)}`;
      $('storCounts').innerHTML=`<span><b>${d.dirs}</b> thư mục</span><span><b>${d.audioFiles}</b> nhạc</span><span><b>${d.lrcFiles}</b> .lrc</span>`+(d.partFiles?`<span style="color:var(--amber)"><b>${d.partFiles}</b> tệp tạm</span>`:'');
    }else{
      mb.textContent='Chưa gắn';mb.className='badge err';
      $('storBar').style.width='0%';$('storSpace').textContent='Không phát hiện thẻ microSD';
      $('storCounts').innerHTML='';
    }
  }catch(e){$('storMount').textContent='Lỗi';$('storMount').className='badge err'}
}
async function unmountSd(){
  if(!confirm('Ngắt an toàn thẻ SD? Nhạc đang phát trên SD sẽ dừng.'))return;
  try{await post('/api/sd/unmount');toast('Đã ngắt thẻ SD an toàn','ok');loadSdStatus(false);loadSdDir('/',true);refresh(true)}catch(e){toast(e.message,'err')}
}
async function remountSd(){
  try{await post('/api/sd/remount');toast('Đã gắn lại thẻ SD','ok');loadSdStatus(true);loadSdDir('/',true);refresh(true)}catch(e){toast('Không gắn được thẻ SD: '+e.message,'err')}
}
function setFmFilter(f){
  sdFilter=f;
  document.querySelectorAll('#fmChips .chip').forEach(c=>c.classList.toggle('active',c.dataset.f===f));
  loadSdDir(sdPath,true);
}
function debFmSearch(){clearTimeout(fmTimer);fmTimer=setTimeout(()=>loadSdDir(sdPath,true),240)}
function toggleFmView(){sdGrid=!sdGrid;$('fmList').classList.toggle('grid',sdGrid)}
function toggleSelectMode(force){
  sdSelecting=force!==undefined?force:!sdSelecting;
  if(!sdSelecting)sdSel.clear();
  $('fmList').classList.toggle('selecting',sdSelecting);
  $('btnFmSel').textContent=sdSelecting?'Xong':'Chọn';
  updateMbar();
  renderFmItems();
}
function updateMbar(){
  $('mbar').classList.toggle('show',sdSelecting&&sdSel.size>0);
  $('mbarCnt').textContent=sdSel.size+' đã chọn';
}
function selAllFm(){sdItems.filter(i=>!i.protected).forEach(i=>sdSel.add(i.path));updateMbar();renderFmItems()}
function clearSelFm(){sdSel.clear();updateMbar();renderFmItems()}

function renderCrumb(path){
  const parts=path.split('/').filter(Boolean);
  let html=`<button onclick="loadSdDir('/',true)">/</button>`;
  let acc='';
  parts.forEach(p=>{acc+='/'+p;const cp=acc;html+=`<span class="sep">›</span><button onclick="loadSdDir('${esc(cp).replace(/'/g,"\\'")}',true)">${esc(p)}</button>`});
  if(path!=='/'){const par=path.slice(0,path.lastIndexOf('/'))||'/';html=`<button onclick="loadSdDir('${esc(par).replace(/'/g,"\\'")}',true)" title="Thư mục cha">↑</button>`+html}
  $('fmCrumb').innerHTML=html;
}
async function loadSdDir(path,reset=false){
  sdPath=path||'/';
  renderCrumb(sdPath);
  if(reset){sdOffset=0;sdItems=[];sdSel.clear();updateMbar()}
  const q=$('fmSearch').value.trim(),sort=$('fmSort').value;
  try{
    let r=await fetch(`/api/sd/list?path=${encodeURIComponent(sdPath)}&offset=${sdOffset}&limit=40&filter=${sdFilter}&sort=${sort}&q=${encodeURIComponent(q)}`);
    let d=await r.json();
    if(!r.ok)throw new Error(d.error||'Lỗi đọc thẻ SD');
    sdItems=reset?(d.items||[]):sdItems.concat(d.items||[]);
    sdHasMore=!!d.hasMore;
    sdOffset=sdItems.length;
    $('fmMore').style.display=sdHasMore?'block':'none';
    renderFmItems();
  }catch(e){
    $('fmList').innerHTML=`<div class="empty">${ICCONS_SD_EMPTY()}<div style="font-weight:700;margin-bottom:6px">${esc(e.message)}</div><button class="green" onclick="remountSd()">Gắn lại SD</button></div>`;
    $('fmMore').style.display='none';
  }
}
function loadMoreSd(){loadSdDir(sdPath,false)}
function renderFmItems(){
  const box=$('fmList');
  box.className='fm-list'+(sdGrid?' grid':'')+(sdSelecting?' selecting':'');
  if(!sdItems.length){box.innerHTML='<div class="empty"><div style="font-weight:700">Thư mục trống</div><div class="small">Bấm nút + để tạo thư mục hoặc tải tệp lên.</div></div>';return}
  box.innerHTML=sdItems.map((it,i)=>{
    const sel=sdSel.has(it.path);
    const ico=ICONS[it.type]||ICONS.other;
    const sub=it.isDir?'Thư mục':`${fmtBytes(it.size)}${it.hasLrc?' · <span class="badge ok">.lrc</span>':''}${it.protected?' · <span class="badge warn">Khóa</span>':''}`;
    return `<div class="fm-row${sel?' sel':''}" onclick="onFmTap(${i})">
      <input type="checkbox" class="fm-chk" ${sel?'checked':''} ${it.protected?'disabled':''} onclick="event.stopPropagation();toggleSelPath('${esc(it.path).replace(/'/g,"\\'")}')">
      <div class="fm-ico ${esc(it.type)}">${ico}</div>
      <div class="fm-info"><div class="fm-name">${esc(it.name)}</div><div class="fm-sub">${sub}</div></div>
      <button type="button" class="fm-more" onclick="event.stopPropagation();openFmMenu(${i})" aria-label="Menu">${ICONS.dots}</button>
    </div>`;
  }).join('');
}
function toggleSelPath(p){if(sdSel.has(p))sdSel.delete(p);else sdSel.add(p);updateMbar();renderFmItems()}
async function onFmTap(i){
  const it=sdItems[i];if(!it)return;
  if(sdSelecting){if(!it.protected)toggleSelPath(it.path);return}
  if(it.isDir){loadSdDir(it.path,true);return}
  if(it.type==='audio'){
    try{
      let lib=await (await fetch('/api/sd/library?q='+encodeURIComponent(it.name)+'&limit=50')).json();
      let match=(lib.tracks||[]).find(t=>t.path===it.path);
      if(match)cmd('play',{index:match.index});
      else toast('Bài chưa có trong chỉ mục, hãy bấm Quét lại nhạc','err');
    }catch{toast('Không phát được bài này','err')}
    return;
  }
  if(it.type==='lrc'||it.type==='text'){previewText(it.path,it.name);return}
  openFmMenu(i);
}
async function previewText(path,name){
  $('mPrevTitle').textContent=name;
  $('mPrevBody').innerHTML='<div class="muted small">Đang đọc…</div>';
  openModal('mPrev');
  try{
    let r=await fetch('/api/sd/read?path='+encodeURIComponent(path));
    if(!r.ok)throw new Error(await r.text());
    let txt=await r.text();
    $('mPrevBody').innerHTML=`<pre class="preview">${esc(txt)}</pre>`;
  }catch(e){$('mPrevBody').innerHTML=`<div class="muted">${esc(e.message)}</div>`}
}
function openFmMenu(i){
  const it=sdItems[i];if(!it)return;
  const ep=esc(it.path).replace(/'/g,"\\'");
  $('mMenuTitle').textContent=it.name;
  let h='';
  if(!it.isDir&&it.type==='audio')h+=`<button class="menu-item" onclick="closeModal('mMenu');onFmTap(${i})">▶ Phát ngay</button>`;
  if(!it.isDir&&(it.type==='lrc'||it.type==='text'))h+=`<button class="menu-item" onclick="closeModal('mMenu');previewText('${ep}','${esc(it.name).replace(/'/g,"\\'")}')">👁 Xem trước</button>`;
  if(!it.isDir)h+=`<a class="menu-item" style="text-decoration:none;color:var(--text)" href="/api/sd/download?path=${encodeURIComponent(it.path)}" onclick="closeModal('mMenu')">⬇ Tải về điện thoại</a>`;
  if(!it.protected){
    h+=`<button class="menu-item" onclick="closeModal('mMenu');promptRename('${ep}','${esc(it.name).replace(/'/g,"\\'")}',${it.hasLrc?'true':'false'})">✎ Đổi tên</button>`;
    h+=`<button class="menu-item" onclick="closeModal('mMenu');openDirPicker('Di chuyển tới…',d=>doMove('${ep}',d,${it.hasLrc?'true':'false'}))">⇄ Di chuyển</button>`;
    if(!it.isDir)h+=`<button class="menu-item" onclick="closeModal('mMenu');openDirPicker('Sao chép tới…',d=>doCopy('${ep}',d,${it.hasLrc?'true':'false'}))">⧉ Sao chép</button>`;
  }
  h+=`<button class="menu-item" onclick="closeModal('mMenu');showInfo('${ep}')">ℹ Xem thông tin</button>`;
  if(!it.protected)h+=`<button class="menu-item danger" onclick="closeModal('mMenu');confirmDelete('${ep}',${it.isDir?'true':'false'},${it.hasLrc?'true':'false'},false)">🗑 Xóa</button>`;
  $('mMenuBody').innerHTML=h;
  openModal('mMenu');
}
async function promptRename(path,oldName,hasLrc){
  let nn=prompt('Nhập tên mới:',oldName);if(!nn||nn===oldName)return;
  let withLrc=hasLrc?confirm('Bài này có tệp lời .lrc đi kèm. Đổi tên kèm .lrc luôn?'):false;
  try{await postJson('/api/sd/rename',{path,newName:nn,withLrc:withLrc?'1':'0'});toast('Đã đổi tên','ok');loadSdStatus(true);loadSdDir(sdPath,true);refresh(true)}catch(e){toast('Lỗi: '+e.message,'err')}
}
async function doMove(path,destDir,hasLrc){
  try{await postJson('/api/sd/move',{path,destDir,withLrc:hasLrc?'1':'0'});toast('Đã di chuyển','ok');loadSdStatus(true);loadSdDir(sdPath,true);refresh(true)}catch(e){toast('Lỗi: '+e.message,'err')}
}
async function doCopy(path,destDir,hasLrc){
  try{await postJson('/api/sd/copy',{path,destDir,withLrc:hasLrc?'1':'0'});toast('Đã sao chép','ok');loadSdStatus(true);loadSdDir(sdPath,true);refresh(true)}catch(e){toast('Lỗi: '+e.message,'err')}
}
async function showInfo(path){
  try{
    let d=await (await fetch('/api/sd/info?path='+encodeURIComponent(path))).json();
    $('mPrevTitle').textContent='Thông tin tệp';
    $('mPrevBody').innerHTML=`<div class="small" style="line-height:1.9">
      <div><b>Tên:</b> ${esc(d.name)}</div>
      <div><b>Đường dẫn:</b> ${esc(d.path)}</div>
      <div><b>Loại:</b> ${d.isDir?'Thư mục':esc(d.ext||d.type)}</div>
      <div><b>Dung lượng:</b> ${d.isDir?'—':fmtBytes(d.size)}</div>
      <div><b>Lời .lrc:</b> ${d.hasLrc?'Có ('+esc(d.lrcPath)+')':'Không'}</div>
      <div><b>Bảo vệ:</b> ${d.protected?'Có (tệp hệ thống)':'Không'}</div>
    </div>`;
    openModal('mPrev');
  }catch(e){toast(e.message,'err')}
}
async function confirmDelete(path,isDir,hasLrc,fromLib){
  if(!confirm(`Xóa ${isDir?'thư mục (kèm nội dung bên trong)':'tệp'}:\n${path}?`))return;
  let withLrc=(!isDir&&hasLrc)?confirm('Xóa kèm tệp lời .lrc đi kèm?'):false;
  try{
    await postJson('/api/sd/delete',{path,withLrc:withLrc?'1':'0'});
    toast('Đã xóa','ok');
    await refresh(true);
    if(fromLib)loadLibrary();
    if(activeTab==='sd'){loadSdStatus(true);loadSdDir(sdPath,true)}
  }catch(e){toast('Lỗi xóa: '+e.message,'err')}
}
async function openDirPicker(title,cb){
  $('mPickTitle').textContent=title;pickCb=cb;pickDir='/';
  try{let d=await (await fetch('/api/sd/dirs')).json();sdDirsCache=d.dirs||['/']}catch{sdDirsCache=['/']}
  renderDirPicker();
  $('mPickOk').onclick=()=>{closeModal('mPick');if(pickCb)pickCb(pickDir)};
  openModal('mPick');
}
function renderDirPicker(){
  $('mPickList').innerHTML=sdDirsCache.map(p=>`<div class="fm-row${p===pickDir?' sel':''}" onclick="pickDir='${esc(p).replace(/'/g,"\\'")}';renderDirPicker()"><div class="fm-ico dir">${ICONS.dir}</div><div class="fm-info"><div class="fm-name">${esc(p==='/'?'/ (Thư mục gốc)':p)}</div></div></div>`).join('');
}
async function batchDelete(){
  const arr=[...sdSel];if(!arr.length)return;
  if(!confirm(`Xóa ${arr.length} mục đã chọn?`))return;
  try{let d=await postJson('/api/sd/batch',{action:'delete',paths:JSON.stringify(arr),withLrc:'1'});toast(`Đã xóa ${d.succeeded}/${arr.length} mục`,d.failed?'err':'ok');toggleSelectMode(false);loadSdStatus(true);loadSdDir(sdPath,true);refresh(true)}catch(e){toast(e.message,'err')}
}
async function batchMove(){
  const arr=[...sdSel];if(!arr.length)return;
  openDirPicker(`Di chuyển ${arr.length} mục tới…`,async destDir=>{
    try{let d=await postJson('/api/sd/batch',{action:'move',paths:JSON.stringify(arr),destDir,withLrc:'1'});toast(`Đã chuyển ${d.succeeded}/${arr.length} mục`,d.failed?'err':'ok');toggleSelectMode(false);loadSdStatus(true);loadSdDir(sdPath,true);refresh(true)}catch(e){toast(e.message,'err')}
  });
}
async function cleanupTempSd(){
  try{let d=await postJson('/api/sd/cleanup');toast(`Đã dọn ${d.deleted} tệp tạm (${fmtBytes(d.freedBytes)})`,'ok');loadSdStatus(true);loadSdDir(sdPath,true)}catch(e){toast(e.message,'err')}
}
function openFabMenu(){
  $('mMenuTitle').textContent='Thao tác nhanh trên SD';
  $('mMenuBody').innerHTML=`
    <button class="menu-item" onclick="closeModal('mMenu');promptMkdir()">📁 Tạo thư mục mới</button>
    <button class="menu-item" onclick="closeModal('mMenu');openUpload()">⬆ Tải tệp lên từ điện thoại</button>
    <button class="menu-item" onclick="closeModal('mMenu');cleanupTempSd()">🧹 Dọn tệp tạm (.part/.tmp)</button>
    <button class="menu-item" onclick="closeModal('mMenu');cmd('rescan')">↻ Quét lại thư viện nhạc</button>`;
  openModal('mMenu');
}
async function promptMkdir(){
  let name=prompt('Tên thư mục mới (trong '+sdPath+'):');if(!name)return;
  try{await postJson('/api/sd/mkdir',{parent:sdPath,name});toast('Đã tạo thư mục','ok');loadSdStatus(true);loadSdDir(sdPath,true)}catch(e){toast('Lỗi: '+e.message,'err')}
}
/* ---------- MULTI-FILE CHUNKED UPLOAD ---------- */
function openUpload(){
  $('upDirLbl').textContent=sdPath;
  $('upInput').value='';$('upList').innerHTML='';$('upCancelBtn').style.display='none';
  openModal('mUp');
}
function cancelUploads(){upAbort=true;if(upXhr)upXhr.abort()}
async function queueUploads(files){
  if(!files||!files.length)return;
  upAbort=false;$('upCancelBtn').style.display='inline-flex';
  const list=$('upList');
  const arr=[...files];
  list.innerHTML=arr.map((f,i)=>`<div class="up-item" id="up-${i}"><div class="small" style="display:flex;justify-content:space-between;gap:8px"><span style="overflow:hidden;text-overflow:ellipsis;white-space:nowrap">${esc(f.name)}</span><span id="up-st-${i}" class="muted">Chờ</span></div><div class="pbar" style="margin-top:6px"><i id="up-bar-${i}"></i></div></div>`).join('');
  for(let i=0;i<arr.length;i++){
    if(upAbort){$('up-st-'+i).textContent='Đã hủy';continue}
    try{
      await uploadOneFile(arr[i],i);
      $('up-st-'+i).textContent='Xong';$('up-bar-'+i).style.width='100%';$('up-bar-'+i).style.background='var(--green)';
    }catch(e){
      $('up-st-'+i).textContent=upAbort?'Đã hủy':'Lỗi';$('up-bar-'+i).style.background='var(--red)';
      if(!upAbort)toast('Lỗi upload '+arr[i].name+': '+e.message,'err');
    }
  }
  $('upCancelBtn').style.display='none';
  loadSdStatus(true);loadSdDir(sdPath,true);refresh(true);
}
function uploadOneFile(file,i){
  return new Promise((res,rej)=>{
    const fd=new FormData();fd.append('file',file,file.name);
    const xhr=new XMLHttpRequest();upXhr=xhr;
    xhr.open('POST','/api/sd/upload?dir='+encodeURIComponent(sdPath),true);
    xhr.upload.onprogress=e=>{if(e.lengthComputable){let p=Math.round(e.loaded*100/e.total);$('up-bar-'+i).style.width=p+'%';$('up-st-'+i).textContent=p+'%'}};
    xhr.onload=()=>{upXhr=null;if(xhr.status>=200&&xhr.status<300)res();else{let msg='HTTP '+xhr.status;try{msg=JSON.parse(xhr.responseText).error||msg}catch{}rej(new Error(msg))}};
    xhr.onerror=()=>{upXhr=null;rej(new Error('Mất kết nối'))};
    xhr.onabort=()=>{upXhr=null;rej(new Error('Đã hủy'))};
    xhr.send(fd);
  });
}

/* ---------- WIFI & STREAM ---------- */
async function scanWifi(){try{$('scanResults').innerHTML='<div class="muted small">Đang quét mạng…</div>';await fetch('/api/scan');let data=null;for(let i=0;i<40;i++){await new Promise(r=>setTimeout(r,400));let r=await fetch('/api/scan_results');if(r.status===202)continue;data=await r.json();break}found=data||[];$('scanResults').innerHTML=found.map((w,i)=>`<div class="item"><span>${esc(w.ssid)} · ${w.rssi} dBm${w.open?' · mở':' · khóa'}</span><button class="sm" onclick="chooseWifi(${i})">Chọn</button></div>`).join('')||'<div class="muted small">Không tìm thấy mạng</div>'}catch(e){toast('Quét mạng lỗi','err')}}
function chooseWifi(i){let w=found[i];if(!w)return;$('wifiSsid').value=w.ssid;$('wifiPassword').value='';$('wifiPassword').focus();toast(w.open?'Mạng mở: bấm Kết nối':'Nhập mật khẩu rồi bấm Kết nối')}
function connectWifi(e){e.preventDefault();let f=new FormData(e.target);cmd('wifi',{ssid:f.get('ssid'),password:f.get('password')})}
async function playUrl(e){
  e.preventDefault();let f=new FormData(e.target);let url=f.get('url'),name=f.get('name');
  try{
    await post('/api/control',{action:'url',url,name});
    if(!sessionSources.some(x=>x.url===url))sessionSources.unshift({name,url});
    if(sessionSources.length>10)sessionSources.pop();
    toast('Đang phát stream','ok');switchTab('play');await refresh(true);
  }catch(x){toast(x.message,'err')}
}
refresh();setInterval(()=>refresh(false),3000);
</script></body></html>)webhtml";
