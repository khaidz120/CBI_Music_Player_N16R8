#pragma once
// Auto-generated offline Web UI for CBI Music Player v1.5.1 (inline CSS/JS/SVG, stored in flash PROGMEM).
// Source parts live outside the repo; edit src/web_ui.h via the assembler or directly if needed.
static const char ADMIN_PAGE_HTML[] PROGMEM = R"adminhtml(<!doctype html>
<html lang="vi">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#0d1830">
<meta name="color-scheme" content="dark">
<title>CBI Music Player</title>
<style>
:root{color-scheme:dark;--bg:#080d19;--panel:#111b2d;--panel2:#0c1525;--line:#26344a;--line2:#34445d;--text:#edf3ff;--muted:#9eabc1;--blue:#4c9dff;--green:#44d49b;--danger:#ff6b6b;--amber:#f5b94a;--shadow:0 12px 30px #0003}
*{box-sizing:border-box}
[hidden]{display:none!important}
html,body{max-width:100%;overflow-x:hidden}
body{margin:0;background:linear-gradient(145deg,#0d1830,var(--bg) 45%);color:var(--text);font:15px/1.4 system-ui,-apple-system,"Segoe UI",sans-serif}
body.no-scroll{overflow:hidden}
button,.btn{display:inline-flex;align-items:center;justify-content:center;gap:6px;border:1px solid var(--line2);border-radius:12px;background:#202d43;color:var(--text);min-height:44px;padding:0 13px;font:inherit;font-weight:600;cursor:pointer;text-decoration:none;touch-action:manipulation;max-width:100%}
button.primary,.btn.primary{background:var(--blue);border-color:var(--blue);color:#06152b;font-weight:800}
button.danger{background:#3a1f28;border-color:#6c2f3e;color:#ffd4da}
button.ghost{background:transparent}
button.small-btn{min-height:38px;padding:0 11px;font-size:13px;border-radius:10px}
button:disabled{opacity:.48;cursor:not-allowed}
button:not(:disabled):active,.btn:active{transform:scale(.98)}
button svg,.btn svg{width:20px;height:20px;flex:none;stroke:currentColor;fill:none;stroke-width:1.8;stroke-linecap:round;stroke-linejoin:round}
input,select{background:#0b1322;border:1px solid var(--line2);border-radius:11px;min-height:44px;padding:9px 11px;color:var(--text);font:inherit;max-width:100%;min-width:0}
input[type=checkbox]{min-height:0;width:20px;height:20px;accent-color:var(--blue);flex:none;padding:0}
input[type=range]{min-height:0;padding:0;accent-color:var(--blue);width:100%}
input[type=file]{padding:8px;width:100%}
input:disabled,select:disabled{opacity:.55}
.wrap{width:100%;max-width:980px;margin:auto;padding:14px 14px 90px}
.top{display:flex;justify-content:space-between;gap:12px;align-items:center;margin:4px 0 12px}
.brand{font-weight:800;font-size:20px;line-height:1.2}
.status{font-size:12px;color:var(--muted);text-align:right;max-width:48%}
.tabs{display:flex;gap:6px;background:#0b1322;border:1px solid var(--line);border-radius:14px;padding:4px;margin:0 0 14px;position:sticky;top:6px;z-index:30;box-shadow:0 8px 20px #0005}
.tab{flex:1;background:transparent;border-color:transparent;min-width:0}
.tab.active{background:var(--blue);border-color:var(--blue);color:#06152b}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,350px),1fr));gap:14px;align-items:start}
.card{background:rgba(17,27,45,.94);border:1px solid var(--line);border-radius:18px;padding:15px;box-shadow:var(--shadow);min-width:0}
.card.flat{box-shadow:none}
.card-head{display:flex;justify-content:space-between;align-items:center;gap:10px;margin:0 0 10px}
.card-head h2{margin:0}
h2{font-size:17px;margin:0 0 10px;line-height:1.25}
h3{font-size:14px;margin:16px 0 8px;color:#c9d7ef}
.head-actions{display:flex;gap:7px;align-items:center;flex:none}
.icon-btn{position:relative;width:44px;height:44px;min-height:44px;padding:0;border-radius:13px;flex:none}
.icon-btn.small{width:40px;height:40px;min-height:40px;border-radius:11px}
.icon-btn svg{width:23px;height:23px}
.icon-btn .badge{position:absolute;right:-4px;bottom:-4px;min-width:21px;height:21px;border-radius:11px;background:var(--green);color:#03251a;font-size:11px;font-weight:800;display:flex;align-items:center;justify-content:center;padding:0 5px;border:2px solid var(--panel);line-height:1}
.player{display:flex;align-items:center;gap:14px;min-width:0}
.cover{width:88px;height:88px;object-fit:cover;border-radius:13px;background:#28344c;flex:none}
.now{min-width:0;flex:1}
.title{font-weight:700;overflow-wrap:anywhere}
.artist,.muted{font-size:13px;color:var(--muted)}
.small{font-size:12px}
.source-hint{margin-top:4px;font-size:12px;color:var(--green);overflow-wrap:anywhere}
.np-progress{margin-top:8px}
.np-progress .meter{margin:0 0 2px}
.np-progress .row-between{font-variant-numeric:tabular-nums;line-height:1.2}
.controls{display:flex;gap:8px;flex-wrap:wrap;margin-top:12px}
.row{display:flex;gap:8px;align-items:center;flex-wrap:wrap;margin:8px 0}
.row input:not([type=checkbox]):not([type=range]):not([type=file]),.row select{flex:1;min-width:125px}
.list{display:grid;gap:7px;max-height:290px;overflow:auto;padding-right:2px}
.item{display:flex;justify-content:space-between;align-items:center;gap:8px;background:var(--panel2);border:1px solid var(--line);border-radius:11px;padding:9px 10px;min-width:0}
.item>span:first-child{overflow-wrap:anywhere;min-width:0}
.item button{padding:0 10px;min-height:40px;flex:none}
.toggle{display:flex;align-items:center;gap:9px;min-height:44px;cursor:pointer;user-select:none}
.toggle input{accent-color:var(--blue)}
.divider{height:1px;background:var(--line);margin:13px 0}
details{margin-top:10px}
details summary{cursor:pointer;min-height:40px;display:flex;align-items:center;color:#c9d7ef;font-weight:600}
form.inline{display:flex;gap:8px;flex-wrap:wrap;margin:8px 0}
form.inline input{flex:1;min-width:130px}
a{color:#8fc2ff}
.toast{position:fixed;top:12px;left:50%;transform:translateX(-50%);z-index:120;background:#17263b;border:1px solid var(--line2);padding:11px 15px;border-radius:12px;display:none;max-width:calc(100vw - 24px);box-shadow:0 12px 34px #000a;overflow-wrap:anywhere;text-align:center}
.meter{height:10px;border-radius:6px;background:#0a1322;border:1px solid var(--line);overflow:hidden;margin:10px 0 6px}
.meter.thin{height:7px;margin:6px 0 0}
.meter>div{height:100%;width:0;background:linear-gradient(90deg,var(--blue),var(--green));transition:width .25s ease}
.row-between{display:flex;justify-content:space-between;align-items:center;gap:10px}
.pill{display:inline-flex;align-items:center;border-radius:999px;padding:4px 10px;font-size:12px;font-weight:700;background:#25344c;color:#d9e6fb;white-space:nowrap}
.pill.ok{background:#123d2f;color:#8df1cb}
.pill.warn{background:#3d3217;color:#f5d58a}
.pill.bad{background:#421e27;color:#ffc1ca}
.pill.blue{background:#18345c;color:#a9d1ff}
.tag{display:inline-flex;align-items:center;font-size:11px;border-radius:6px;padding:1px 6px;border:1px solid var(--line2);color:#c9d7ef;background:#152238;white-space:nowrap}
.tag.lrc{color:#9df1cf;border-color:#24614f;background:#102e27}
.tag.temp{color:#f5d58a;border-color:#665220;background:#2c2513}
.tag.play{display:none;color:#06152b;background:var(--green);border-color:var(--green);font-weight:800}
.tag.protected{color:#ffc1ca;border-color:#6c2f3e;background:#3a1f28}
.storage-line{display:flex;justify-content:space-between;gap:8px;flex-wrap:wrap;font-size:13px;color:var(--muted)}
.storage-stats{display:flex;flex-wrap:wrap;gap:6px;margin-top:10px}
.save-status{margin-top:12px;background:#0b1424;border:1px solid var(--line);border-radius:12px;padding:10px;display:grid;gap:6px}
.save-status.success{border-color:#24614f}
.save-status.error{border-color:#6c2f3e}
.save-status-main{display:flex;justify-content:space-between;align-items:center;gap:8px;font-size:13px;min-width:0}
.save-status-text{overflow-wrap:anywhere;min-width:0}
.sheet-overlay{z-index:60}
.overlay{position:fixed;inset:0;background:#000a;backdrop-filter:blur(2px);opacity:0;visibility:hidden;transition:opacity .2s ease,visibility .2s ease}
.overlay.show{opacity:1;visibility:visible}
.sheet{position:fixed;background:var(--panel);border:1px solid var(--line2);box-shadow:0 18px 50px #000b;display:flex;flex-direction:column;max-width:100vw;z-index:61}
.bottom-sheet{left:0;right:0;bottom:0;max-height:88vh;border-radius:20px 20px 0 0;transform:translateY(102%);transition:transform .24s ease;padding-bottom:env(safe-area-inset-bottom,0)}
.overlay.show .bottom-sheet{transform:translateY(0)}
.drawer{top:0;right:0;bottom:0;width:min(460px,100vw);border-radius:18px 0 0 18px;transform:translateX(102%);transition:transform .24s ease}
.overlay.show .drawer{transform:translateX(0)}
.sheet-head{display:flex;justify-content:space-between;align-items:center;gap:10px;padding:14px 15px 10px;border-bottom:1px solid var(--line);flex:none}
.sheet-title{font-weight:800;font-size:17px}
.sheet-body{padding:13px 15px;overflow-y:auto;overscroll-behavior:contain;display:grid;gap:12px;min-height:0}
.drawer .sheet-body{padding-top:0;gap:9px}
.sheet-foot{display:flex;gap:8px;justify-content:flex-end;padding:12px 15px calc(12px + env(safe-area-inset-bottom,0));border-top:1px solid var(--line);flex:none;flex-wrap:wrap}
.sheet-foot button{flex:1;min-width:100px}
.field{display:grid;gap:6px;min-width:0}
.field>label{font-size:13px;color:#c9d7ef;font-weight:600}
.hint{font-size:12px;color:var(--muted);overflow-wrap:anywhere}
.source-current{background:var(--panel2);border:1px solid var(--line);border-radius:12px;padding:10px;display:flex;gap:9px;align-items:center;min-width:0}
.source-current .grow{min-width:0;flex:1}
.source-name{font-weight:600;overflow-wrap:anywhere}
.recent-title{font-size:12px;color:var(--muted);margin:8px 0 4px}
.chips{display:flex;gap:7px;overflow-x:auto;padding:1px 1px 4px;scrollbar-width:thin;-webkit-overflow-scrolling:touch;max-width:100%}
.chip{flex:none;min-height:40px;padding:0 12px;border-radius:999px;background:#152238;border:1px solid var(--line2);font-size:13px;white-space:nowrap}
.chip.active{background:var(--blue);border-color:var(--blue);color:#06152b}
.probe-box{border-radius:12px;padding:10px 11px;font-size:13px;border:1px solid var(--line);background:#0b1424;overflow-wrap:anywhere;display:flex;gap:8px;align-items:flex-start}
.probe-box.ok{border-color:#24614f;background:#0e241f;color:#b9f6df}
.probe-box.bad{border-color:#6c2f3e;background:#2a151c;color:#ffd0d7}
.probe-box.wait{border-color:#344f79;background:#101e35;color:#bcd8ff}
.probe-box .ico{width:18px;height:18px;flex:none;margin-top:1px}
.probe-box .ico svg{width:18px;height:18px;stroke:currentColor;fill:none;stroke-width:2}
.dialog-overlay,.action-overlay{z-index:80;display:flex;align-items:flex-end;justify-content:center;padding:0}
.dialog{width:min(440px,100vw);background:var(--panel);border:1px solid var(--line2);border-radius:18px 18px 0 0;box-shadow:0 18px 50px #000b;padding:16px 15px calc(15px + env(safe-area-inset-bottom,0));display:grid;gap:11px;max-height:88vh;overflow:auto;transform:translateY(24px);transition:transform .2s ease}
.overlay.show .dialog{transform:translateY(0)}
.dialog-title{font-weight:800;font-size:17px}
.dialog-body{font-size:14px;color:#dbe5f5;overflow-wrap:anywhere}
.dialog-body p{margin:0 0 8px}
.dialog-body ul{margin:6px 0 0;padding-left:20px}
.dialog-body input[type=text],.dialog-body select{width:100%}
.dialog-check{margin-top:2px}
.dialog-error{color:#ffb3bf;font-size:13px;min-height:0;overflow-wrap:anywhere}
.dialog-actions{display:flex;gap:8px;flex-wrap:wrap;justify-content:flex-end;margin-top:2px}
.dialog-actions button{flex:1;min-width:95px}
.action-sheet{left:0;right:0;bottom:0;max-height:85vh;border-radius:20px 20px 0 0;transform:translateY(102%);transition:transform .22s ease;padding-bottom:env(safe-area-inset-bottom,0);z-index:81}
.action-overlay.show .action-sheet{transform:translateY(0)}
.action-head{padding:13px 15px 10px;border-bottom:1px solid var(--line);flex:none}
.action-title{font-weight:800;overflow-wrap:anywhere}
.action-sub{font-size:12px;color:var(--muted);overflow-wrap:anywhere;margin-top:2px}
.action-list{padding:8px 10px 12px;overflow-y:auto;display:grid;gap:5px}
.action-btn{justify-content:flex-start;width:100%;background:transparent;border-color:transparent;font-weight:600;padding:0 12px}
.action-btn:hover{background:#17263b}
.action-btn.danger{color:#ffb3bf;background:transparent;border-color:transparent}
.action-btn svg{width:20px;height:20px}
.empty-state{text-align:center;padding:26px 14px;color:var(--muted);display:grid;gap:10px;justify-items:center;border:1px dashed var(--line2);border-radius:14px;background:#0b1424}
.empty-state strong{color:var(--text);font-size:15px}
.empty-state .empty-ico svg{width:42px;height:42px;stroke:currentColor;fill:none;stroke-width:1.5;color:#6f86a8}
.empty-state .controls{justify-content:center;margin-top:2px}
.spinner{width:20px;height:20px;border:2px solid #ffffff33;border-top-color:var(--blue);border-radius:50%;animation:spin .8s linear infinite;display:inline-block;flex:none}
@keyframes spin{to{transform:rotate(360deg)}}
.mgr-wrap{display:grid;gap:12px;min-width:0}
.storage-card .controls{margin-top:10px}
.fab{position:fixed;right:16px;bottom:calc(18px + env(safe-area-inset-bottom,0));z-index:35;width:56px;height:56px;min-height:56px;border-radius:50%;background:var(--blue);border-color:var(--blue);color:#06152b;box-shadow:0 10px 26px #0009;padding:0}
.fab svg{width:28px;height:28px;stroke-width:2.4}
.sel-bar{position:fixed;left:0;right:0;bottom:0;z-index:40;background:#101c30;border-top:1px solid var(--line2);box-shadow:0 -8px 26px #0008;padding:8px 10px calc(8px + env(safe-area-inset-bottom,0));display:flex;gap:6px;align-items:center;overflow-x:auto}
.sel-bar .sel-count{font-size:12px;color:#dbe5f5;font-weight:700;white-space:nowrap;padding:0 4px}
.sel-bar button{flex:none;min-height:42px;padding:0 10px;font-size:13px}
.mgr-toolbar{display:grid;gap:10px}
.mgr-toolbar .filter-chips{margin:0 -2px}
.mgr-nav{display:flex;align-items:center;gap:7px;min-width:0}
.breadcrumb{display:flex;gap:4px;overflow-x:auto;flex:1;min-width:0;padding:2px 1px;white-space:nowrap}
.crumb{flex:none;background:#152238;border:1px solid var(--line);min-height:40px;padding:0 10px;font-size:13px;border-radius:10px;max-width:190px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;display:inline-block;line-height:38px}
.crumb.current{background:#1b355c;border-color:#315b96;color:#cfe4ff;font-weight:700}
.crumb-sep{color:var(--muted);flex:none;align-self:center}
.mgr-tools-row{display:flex;gap:7px;align-items:center;flex-wrap:wrap}
.search-row{display:flex;align-items:center;gap:6px;flex:1;min-width:160px;background:#0b1322;border:1px solid var(--line2);border-radius:11px;padding:0 9px}
.search-row svg{width:19px;height:19px;stroke:var(--muted);fill:none;stroke-width:1.8;flex:none}
.search-row input{border:0;background:transparent;padding:8px 0;flex:1;min-width:0;width:100%}
.search-row input:focus{outline:none}
.mgr-tools-row select{flex:1;min-width:140px}
.mgr-tools-row .icon-btn{width:44px}
.mgr-meta{font-size:12px;color:var(--muted);display:flex;justify-content:space-between;gap:8px;flex-wrap:wrap}
.mgr-list{display:grid;gap:7px;min-width:0}
.mgr-list.grid{grid-template-columns:repeat(auto-fill,minmax(136px,1fr));gap:9px}
.mgr-item{display:flex;align-items:center;gap:9px;min-height:58px;background:var(--panel2);border:1px solid var(--line);border-radius:12px;padding:7px 7px 7px 9px;cursor:pointer;user-select:none;-webkit-user-select:none;min-width:0;position:relative}
.mgr-item:active{background:#132139}
.mgr-item.sel{border-color:var(--blue);background:#12213b;box-shadow:0 0 0 1px #4c9dff55 inset}
.mgr-item.playing{border-color:#24614f}
.mgr-item.playing .tag.play{display:inline-flex}
.mgr-item .mgr-check{width:24px;height:24px;border-radius:8px;border:1.5px solid #51678a;background:#0a1322;display:none;align-items:center;justify-content:center;flex:none;margin-right:1px}
.select-mode .mgr-item .mgr-check{display:flex}
.mgr-item .mgr-check.on{background:var(--blue);border-color:var(--blue);color:#06152b}
.mgr-item .mgr-check svg{width:16px;height:16px;stroke-width:2.6}
.type-icon{width:42px;height:42px;border-radius:11px;background:#152238;display:flex;align-items:center;justify-content:center;flex:none;color:#9fc4f7}
.type-icon svg{width:24px;height:24px;stroke:currentColor;fill:none;stroke-width:1.8;stroke-linecap:round;stroke-linejoin:round}
.type-icon.audio{color:#83e3bd;background:#102c25}
.type-icon.lrc{color:#f5c86b;background:#2d2613}
.type-icon.txt{color:#bdbfe8;background:#1e2040}
.type-icon.other{color:#a9b6ca}
.type-icon.temp{color:#f5d58a;background:#2c2513}
.type-icon.folder{color:#ffd37a;background:#2c2413}
.mgr-text{flex:1;min-width:0;display:grid;gap:2px}
.mgr-name{font-weight:600;font-size:14px;overflow-wrap:anywhere;line-height:1.25}
.mgr-sub{font-size:12px;color:var(--muted);overflow-wrap:anywhere;display:flex;gap:5px;align-items:center;flex-wrap:wrap}
.mgr-item .more-btn{width:40px;height:40px;min-height:40px;flex:none;background:transparent;border-color:transparent}
.select-mode .mgr-item .more-btn{display:none}
.mgr-list.grid .mgr-item{flex-direction:column;align-items:stretch;padding:10px 8px;gap:6px;min-height:128px}
.mgr-list.grid .type-icon{width:46px;height:46px;margin:2px auto 0}
.mgr-list.grid .mgr-text{text-align:center;justify-items:center}
.mgr-list.grid .mgr-name{font-size:13px;display:-webkit-box;-webkit-line-clamp:3;-webkit-box-orient:vertical;overflow:hidden;overflow-wrap:anywhere}
.mgr-list.grid .mgr-sub{justify-content:center}
.mgr-list.grid .more-btn{position:absolute;right:5px;top:5px}
.mgr-list.grid .mgr-check{position:absolute;left:6px;top:6px;margin:0;z-index:2}
.mgr-list.grid .tag.play{display:inline-flex;color:#06152b;background:var(--green);border-color:var(--green);font-weight:800}
.load-more{width:100%;margin-top:3px}
.upload-panel{display:grid;gap:8px}
.upload-item{background:var(--panel2);border:1px solid var(--line);border-radius:10px;padding:8px 9px;display:grid;gap:5px}
.upload-item .up-line{display:flex;justify-content:space-between;gap:8px;font-size:13px;align-items:baseline}
.upload-item .up-name{overflow-wrap:anywhere;min-width:0;font-weight:600}
.upload-item .up-msg{font-size:12px;color:var(--muted);white-space:nowrap}
.upload-item.error .up-msg{color:#ffb3bf}
.upload-item.done .up-msg{color:#9df1cf}
.saved-tools{display:grid;gap:8px;padding:10px 15px 4px;flex:none}
.saved-list{display:grid;gap:7px}
.saved-item{display:flex;align-items:center;gap:7px;background:var(--panel2);border:1px solid var(--line);border-radius:12px;padding:6px 6px 6px 9px;min-width:0}
.saved-item.playing{border-color:#24614f}
.saved-item .saved-main{display:flex;align-items:center;gap:9px;flex:1;min-width:0;background:transparent;border:0;min-height:48px;padding:0;text-align:left;justify-content:flex-start}
.saved-item .more-btn{width:40px;height:40px;min-height:40px;background:transparent;border-color:transparent;flex:none}
.saved-item.playing .tag.play{display:inline-flex}
.preview-pre{margin:0;white-space:pre-wrap;overflow-wrap:anywhere;background:#0a1322;border:1px solid var(--line);border-radius:10px;padding:10px;font:13px/1.5 ui-monospace,SFMono-Regular,Consolas,monospace;max-height:55vh;overflow:auto;color:#dbe5f5}
.info-grid{display:grid;gap:7px}
.info-row{display:grid;grid-template-columns:86px 1fr;gap:8px;font-size:13px}
.info-row .k{color:var(--muted)}
.info-row .v{overflow-wrap:anywhere;font-weight:500}
@media(min-width:700px){
 .drawer{top:10px;right:10px;bottom:10px;border-radius:18px;height:auto}
 .bottom-sheet{left:50%;right:auto;transform:translate(-50%,102%);width:min(560px,calc(100vw - 24px));bottom:12px;border-radius:20px}
 .overlay.show .bottom-sheet{transform:translate(-50%,0)}
 .dialog-overlay,.action-overlay{align-items:center;padding:16px}
 .dialog{border-radius:18px;width:min(460px,100vw);transform:translateY(12px)}
 .action-sheet{position:relative;left:auto;right:auto;bottom:auto;width:min(480px,100vw);border-radius:18px;transform:translateY(12px);max-height:80vh}
 .overlay.show .action-sheet{transform:translateY(0)}
}
@media(max-width:440px){
 .wrap{padding:10px 10px 86px}
 .brand{font-size:18px}
 .player{align-items:flex-start}
 .cover{width:72px;height:72px}
 .card{padding:13px;border-radius:16px}
 .status{font-size:11px}
 .sheet-head{padding:12px 13px 9px}
 .sheet-body{padding:11px 13px}
 .sheet-foot{padding:10px 13px calc(10px + env(safe-area-inset-bottom,0))}
 .saved-tools{padding:9px 13px 4px}
}
/* YTMusicServer search */
.ytm-search{margin:2px 0 4px}
.ytm-tabs{margin:0 0 2px}
.ytm-list{display:grid;gap:7px;max-height:430px;overflow:auto;padding-right:2px;margin-top:4px}
.ytm-item{display:grid;grid-template-columns:52px minmax(0,1fr);gap:2px 9px;background:var(--panel2);border:1px solid var(--line);border-radius:12px;padding:7px;min-width:0}
.ytm-item.active{border-color:#24614f;background:#10241f}
.ytm-cover{width:52px;height:52px;border-radius:9px;object-fit:cover;background:#1b2840;grid-row:1 / span 2}
.ytm-info{min-width:0;display:grid;gap:2px}
.ytm-title{font-weight:700;font-size:14px;line-height:1.25;overflow-wrap:anywhere;display:-webkit-box;-webkit-line-clamp:2;-webkit-box-orient:vertical;overflow:hidden}
.ytm-sub{font-size:12px;color:var(--muted);overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.ytm-actions{grid-column:2;display:flex;gap:6px;flex-wrap:wrap;margin-top:2px}
.ytm-actions button{min-height:36px;padding:0 11px;font-size:12.5px;border-radius:9px}
.ytm-empty,.ytm-loading{padding:12px 4px;text-align:center}
.ytm-loading{display:flex;align-items:center;justify-content:center;gap:8px}
.ytm-error{color:#ffc1ca}
.ytm-server{margin-top:10px;border-top:1px solid var(--line);padding-top:4px}
.ytm-server summary{min-height:36px;font-size:13px}
.ytm-server-row{margin:4px 0}
.ytm-server-row input{flex:1;min-width:0;font-size:13px}
.ytm-server code{font-size:11.5px;background:#0b1322;border:1px solid var(--line);border-radius:5px;padding:1px 4px;overflow-wrap:anywhere}
.ytm-pager{display:flex;justify-content:center;align-items:center;padding:6px 0 2px;min-height:42px}
.ytm-pager .small-btn{min-height:38px;padding:0 16px;font-size:13px}
</style>
</head>
<body>
<div class="wrap">
<header class="top">
  <div>
    <div class="brand">♫ music DIY by khaidz</div>
    <div class="muted small">ESP32-S3 music player</div>
  </div>
  <div class="status" id="status">Đang đọc trạng thái…</div>
</header>
<nav class="tabs" role="tablist" aria-label="Khu vực quản lý">
  <button type="button" class="tab active" id="tabControl" onclick="switchView('control')">Điều khiển</button>
  <button type="button" class="tab" id="tabManager" onclick="switchView('manager')">Quản lý SD</button>
</nav>
<div class="toast" id="toast" role="status" aria-live="polite"></div>

<div id="viewControl">
  <div class="grid">
    <section class="card">
      <div class="card-head">
        <h2>Đang phát</h2>
        <div class="head-actions">
          <button type="button" class="icon-btn" id="saveButton" onclick="openSaveSheet()" title="Lưu vào SD" aria-label="Lưu vào SD">
            <svg viewBox="0 0 24 24" aria-hidden="true"><rect x="5" y="2.5" width="14" height="19" rx="2.5"/><path d="M5 7.2h4.3v4.1H5"/><path d="M12.2 10.2v6.2m0 0-2.6-2.6m2.6 2.6 2.6-2.6"/></svg>
          </button>
          <button type="button" class="icon-btn" id="savedButton" onclick="openSavedDrawer()" title="Nhạc đã lưu" aria-label="Nhạc đã lưu">
            <svg viewBox="0 0 24 24" aria-hidden="true"><rect x="4.5" y="2.5" width="15" height="19" rx="2.5"/><path d="M4.5 7.2h4.5v4.1H4.5"/><path d="M15 15.8V8.9l3.7-.9v6.9"/><circle cx="13.1" cy="15.8" r="1.6"/><circle cx="16.8" cy="14.9" r="1.5"/></svg>
            <span class="badge" id="savedBadge" hidden>0</span>
          </button>
        </div>
      </div>
      <div class="player">
        <img class="cover" id="coverImage" alt="" style="display:none" onload="this.style.display='block'" onerror="this.style.display='none'">
        <div class="now">
          <div class="title" id="title">Chưa phát nhạc</div>
          <div class="artist" id="artist"></div>
          <div class="muted small" id="playState"></div>
          <div class="np-progress" id="npProgress" hidden>
            <div class="meter thin"><div id="npProgressFill"></div></div>
            <div class="row-between muted small"><span id="npPosition">0:00</span><span id="npDuration">0:00</span></div>
          </div>
          <div class="source-hint" id="playerSourceHint" hidden></div>
        </div>
      </div>
      <div class="controls">
        <button type="button" onclick="cmd('previous')">⏮ Trước</button>
        <button type="button" class="primary" id="playButton" onclick="cmd('toggle')">▶ Phát / tạm dừng</button>
        <button type="button" onclick="cmd('next')">Sau ⏭</button>
        <button type="button" onclick="cmd('stop')">Dừng</button>
        <button type="button" id="muteButton" onclick="cmd('mute')">Tắt tiếng</button>
      </div>
      <div class="row">
        <label for="volume">Âm lượng</label>
        <input id="volume" type="range" min="0" max="14" onchange="cmd('volume',{value:this.value})">
      </div>
      <div class="save-status" id="saveStatusBar" hidden>
        <div class="save-status-main">
          <span class="save-status-text" id="saveStatusText"></span>
          <button type="button" class="small-btn danger" id="saveStatusCancel" onclick="cancelSaveJob()">Hủy lưu</button>
        </div>
        <div class="meter thin"><div id="saveStatusFill"></div></div>
      </div>
    </section>

    <section class="card">
      <h2>Thư viện thẻ SD</h2>
      <div class="muted small" id="sdInfo"></div>
      <div class="controls">
        <button type="button" onclick="cmd('rescan')">↻ Quét lại</button>
        <button type="button" onclick="switchView('manager')">Quản lý SD</button>
      </div>
      <div class="list" id="tracks"></div>
    </section>

    <section class="card">
      <h2>Wi‑Fi</h2>
      <div class="muted" id="wifiInfo"></div>
      <h3>Mạng đã lưu</h3>
      <div class="list" id="saved"></div>
      <div class="row">
        <button type="button" onclick="scanWifi()">⌕ Quét mạng</button>
        <button type="button" onclick="cmd('ap_on')">Bật hotspot máy nghe nhạc</button>
        <button type="button" onclick="cmd('ap_off')">Tắt hotspot</button>
        <a class="btn" href="/wifi-qr">QR hotspot</a>
      </div>
      <div class="list" id="scanResults"></div>
      <h3>Kết nối thủ công</h3>
      <form class="inline" onsubmit="connectWifi(event)">
        <input id="wifiSsid" name="ssid" placeholder="Tên Wi‑Fi (SSID)" required>
        <input id="wifiPassword" name="password" type="password" placeholder="Mật khẩu">
        <button class="primary">Kết nối & khởi động lại</button>
      </form>
      <p class="muted small">Khi Wi‑Fi kết nối thành công, máy khởi động lại và tắt hotspot. Có thể bật hotspot lại tại đây hoặc từ nút bấm trên máy.</p>
    </section>

    <section class="card">
      <h2>Màn hình &amp; lyric</h2>
      <div class="row">
        <label for="theme">Theme</label>
        <select id="theme" onchange="cmd('theme',{value:this.value})">
          <option value="0">Midnight</option>
          <option value="1">Light</option>
          <option value="2">Ocean</option>
        </select>
      </div>
      <div class="row">
        <label for="brightness">Độ sáng</label>
        <input id="brightness" type="range" min="5" max="100" onchange="cmd('brightness',{value:this.value})">
      </div>
      <label class="toggle"><input id="coverToggle" type="checkbox" onchange="cmd('cover',{value:this.checked?1:0})"> Hiện ảnh bìa</label>
      <label class="toggle"><input id="caffeineToggle" type="checkbox" onchange="cmd('caffeine',{value:this.checked?1:0})"> Giữ màn hình luôn bật (Keep Screen On)</label>
      <div class="row">
        <label for="screenTimeout">Hẹn giờ tắt màn hình</label>
        <select id="screenTimeout" onchange="cmd('screen_timeout',{value:this.value})">
          <option value="30">30 giây</option>
          <option value="60">60 giây</option>
          <option value="120">120 giây</option>
          <option value="300">300 giây</option>
          <option value="0">Tắt hẹn giờ (0)</option>
        </select>
      </div>
      <label class="toggle"><input id="lyricAwakeToggle" type="checkbox" onchange="cmd('lyric_awake',{value:this.checked?1:0})"> Giữ màn hình khi đang hát lyric (Lyric awake)</label>
      <div class="divider"></div>
      <label class="toggle"><input id="lyricsToggle" type="checkbox" onchange="cmd('lyrics',{value:this.checked?1:0})"> Lyric tự hiện sau 15 giây</label>
      <div class="row">
        <label for="lyricFont">Phông chữ</label>
        <select id="lyricFont" onchange="cmd('lyrfont',{value:this.value})">
          <option value="0">Cơ bản</option>
          <option value="1">Mảnh</option>
          <option value="2">Đậm</option>
        </select>
        <label for="scale">Tỉ lệ chữ (%)</label>
        <select id="scale" onchange="cmd('scale',{value:this.value})">
          <option value="1">75%</option>
          <option value="2">100%</option>
          <option value="3">150%</option>
        </select>
      </div>
      <div class="row">
        <label for="align">Căn lề</label>
        <select id="align" onchange="cmd('align',{value:this.value})">
          <option value="0">Trái</option>
          <option value="1">Giữa</option>
        </select>
        <label for="layout">Bố cục</label>
        <select id="layout" onchange="cmd('layout',{value:this.value})">
          <option value="0">5 dòng</option>
          <option value="1">Dòng hiện tại</option>
        </select>
      </div>
      <div class="row">
        <label for="lyrColor">Màu chữ</label>
        <select id="lyrColor" onchange="cmd('lyrcolor',{value:this.value})">
          <option value="0">Trắng</option>
          <option value="1">Vàng</option>
          <option value="2">Xanh cyan</option>
          <option value="3">Hồng</option>
          <option value="4">Xanh lá</option>
          <option value="5">Cam</option>
          <option value="6">Tím</option>
          <option value="7">Đỏ</option>
        </select>
        <label for="lyricColorMode">Chế độ màu</label>
        <select id="lyricColorMode" onchange="cmd('lyrcolormode',{value:this.value})">
          <option value="0">Một màu</option>
          <option value="1">Cầu vồng từng dòng</option>
          <option value="2">Cầu vồng chuyển động</option>
        </select>
      </div>
      <div class="row">
        <label for="lyricColor2">Màu thứ hai (chuyển sắc)</label>
        <select id="lyricColor2" onchange="cmd('lyrcolor2',{value:this.value})">
          <option value="0">Tắt</option>
          <option value="1">Trắng</option>
          <option value="2">Vàng</option>
          <option value="3">Xanh cyan</option>
          <option value="4">Hồng</option>
          <option value="5">Xanh lá</option>
          <option value="6">Cam</option>
          <option value="7">Tím</option>
          <option value="8">Đỏ</option>
        </select>
      </div>
      <div class="row">
        <label for="lyricAppear">Hiệu ứng xuất hiện</label>
        <select id="lyricAppear" onchange="cmd('lyrappear',{value:this.value})">
          <option value="0">Mờ dần</option>
          <option value="1">Pop</option>
          <option value="2">Bay lên</option>
          <option value="3">Rơi xuống</option>
          <option value="4">Trượt</option>
        </select>
        <label for="lyricDisappear">Hiệu ứng biến mất</label>
        <select id="lyricDisappear" onchange="cmd('lyrdisappear',{value:this.value})">
          <option value="0">Mờ dần</option>
          <option value="1">Đi lên</option>
          <option value="2">Đi xuống</option>
          <option value="3">Thu nhỏ</option>
        </select>
      </div>
      <div class="row">
        <label for="lyricMotion">Chuyển động khi hiện</label>
        <select id="lyricMotion" onchange="cmd('lyrmotion',{value:this.value})">
          <option value="0">Đứng yên</option>
          <option value="1">Sóng</option>
          <option value="2">Nảy</option>
          <option value="3">Trôi nổi</option>
          <option value="4">Đung đưa</option>
        </select>
      </div>
      <div class="row">
        <label for="lyricSpacing">Khoảng cách chữ &amp; dòng (%)</label>
        <input id="lyricSpacing" type="range" min="80" max="140" step="5" onchange="cmd('lyrspacing',{value:this.value})">
      </div>
      <div class="row">
        <label for="lyricMaxChars">Giới hạn chữ mỗi dòng</label>
        <input id="lyricMaxChars" type="range" min="20" max="100" step="10" onchange="cmd('lyrmaxchars',{value:this.value})">
      </div>
      <label class="toggle"><input id="lyricUppercase" type="checkbox" onchange="cmd('lyrupper',{value:this.checked?1:0})"> CHỮ IN HOA</label>
      <label class="toggle"><input id="scroll" type="checkbox" onchange="cmd('scroll',{value:this.checked?1:0})"> Chạy chữ dài</label>
      <div class="row">
        <label for="offset">Lệch lyric (ms)</label>
        <input id="offset" type="number" step="50" onchange="cmd('offset',{value:this.value})">
      </div>
      <p class="muted small">Các tùy chọn 3D (cỡ chữ 3D, khoảng cách 3D, bối cảnh 3D) đã được lược bỏ vì màn hình TFT không hỗ trợ.</p>
      <p class="muted small">Độ sáng cần BL màn hình nối GPIO21.</p>
    </section>

    <section class="card" id="bleCard">
      <div class="card-head">
        <h2>iPhone Companion (BLE)</h2>
        <span class="pill" id="blePill">Đang đọc…</span>
      </div>
      <div class="muted small" id="bleInfo">Đang đọc trạng thái BLE…</div>
      <label class="toggle"><input id="bleToggle" type="checkbox" onchange="cmd('ble',{value:this.checked?1:0})"> Bật BLE Companion (ANCS + HID)</label>
      <div class="row">
        <button type="button" class="danger" onclick="resetBlePairing()">Xóa ghép nối BLE</button>
      </div>
      <label class="toggle"><input id="ancsToggle" type="checkbox" onchange="cmd('ancs',{value:this.checked?1:0})"> Nhận thông báo ANCS (kể cả cuộc gọi đến)</label>
      <label class="toggle"><input id="amsToggle" type="checkbox" onchange="cmd('ams',{value:this.checked?1:0})"> Bật Apple Media Service (AMS, tùy chọn)</label>
      <p class="muted small">BLE dùng chung một kết nối cho HID (tìm iPhone), ANCS và AMS. Khi tắt BLE, máy giải phóng RAM của stack BLE; tìm iPhone qua BLE sẽ bật tạm 18 giây rồi tự tắt. Đổi cài đặt BLE/ANCS/AMS trên máy cũng nằm trong Cài đặt → BLE (iPhone).</p>
    </section>

    <section class="card" id="findCard">
      <div class="card-head">
        <h2>Find My</h2>
        <span class="pill" id="findPill">Đang đọc…</span>
      </div>
      <div class="muted small" id="findInfo">Đang đọc trạng thái Find My…</div>
      <div class="row">
        <label for="findMode">Chế độ tìm iPhone</label>
        <select id="findMode" onchange="cmd('find_mode',{value:this.value})">
          <option value="0">Auto (Bark nếu dùng được, không thì BLE)</option>
          <option value="1">Chỉ Bark Critical Alert</option>
          <option value="2">Chỉ BLE HID</option>
        </select>
      </div>
      <label class="toggle"><input id="barkEnabledToggle" type="checkbox" onchange="cmd('bark',{value:this.checked?1:0})"> Bật Bark Critical Alert</label>
      <div class="row">
        <label for="barkServer">Máy chủ Bark</label>
        <input id="barkServer" type="url" inputmode="url" autocomplete="off" spellcheck="false" placeholder="https://api.day.app" onchange="saveBarkServer()">
      </div>
      <div class="row">
        <label for="barkKey">Bark key</label>
        <input id="barkKey" type="password" autocomplete="new-password" spellcheck="false" placeholder="Nhập key mới để lưu / thay thế" onkeydown="if(event.key==='Enter'){event.preventDefault();saveBarkKey();}">
        <button type="button" class="small-btn" onclick="saveBarkKey()">Lưu key</button>
      </div>
      <div class="muted small" id="barkInfo">Chưa đọc cấu hình Bark.</div>
      <label class="toggle"><input id="bleBoostToggle" type="checkbox" onchange="cmd('ble_media_boost',{value:this.checked?1:0})"> Tăng tốc BLE media (connection interval ngắn)</label>
      <label class="toggle"><input id="findBeepToggle" type="checkbox" onchange="cmd('find_beep',{value:this.checked?1:0})"> Bíp nhẹ qua tai nghe khi tìm máy ESP32</label>
      <div class="controls">
        <button type="button" class="primary" onclick="runFindIphone()">Tìm iPhone</button>
        <button type="button" id="findPlayerButton" onclick="findPlayer()">Tìm máy ESP32 (Find)</button>
      </div>
      <p class="muted small">Bark gửi qua worker mạng (không chặn trình phát) với Critical Alert; key chỉ lưu trong NVS và không bao giờ được trả lại qua /api/state. Tìm máy ESP32 sẽ đánh thức màn hình, nháy đèn 100% và bíp nhẹ nếu phát hiện tai nghe và bật tùy chọn bíp.</p>
    </section>

    <section class="card" id="ytmCard">
      <div class="card-head">
        <h2>Tìm nhạc trực tuyến</h2>
        <span class="pill blue">YouTube Music</span>
      </div>
      <form class="inline ytm-search" onsubmit="ytmSearch(event)">
        <input id="ytmQuery" type="search" placeholder="Tìm bài hát, ca sĩ trên YouTube Music…" autocomplete="off">
        <button class="primary" type="submit">Tìm</button>
      </form>
      <div class="chips ytm-tabs" id="ytmTabs" role="tablist" aria-label="Gợi ý nhạc">
        <button type="button" class="chip active" data-ytm-tab="trending" onclick="ytmLoadFeed('trending', this)">Thịnh hành</button>
        <button type="button" class="chip" data-ytm-tab="vpop" onclick="ytmLoadFeed('vpop', this)">V-Pop</button>
        <button type="button" class="chip" data-ytm-tab="usuk" onclick="ytmLoadFeed('usuk', this)">US-UK</button>
        <button type="button" class="chip" data-ytm-tab="lofi" onclick="ytmLoadFeed('lofi', this)">Lo-Fi</button>
        <button type="button" class="chip" data-ytm-tab="ballad" onclick="ytmLoadFeed('ballad', this)">Ballad</button>
        <button type="button" class="chip" data-ytm-tab="remix" onclick="ytmLoadFeed('remix', this)">Remix</button>
      </div>
      <div class="ytm-list" id="ytmResults"><div class="ytm-empty muted small">Đang tải gợi ý…</div></div>
      <details class="ytm-server" open>
        <summary>Kết nối máy chủ (IP / Cloudflare)</summary>
        <div class="row ytm-server-row">
          <input id="ytmServer" type="text" inputmode="url" placeholder="IP hoặc link Cloudflare (vd: 192.168.0.5)" autocomplete="off" spellcheck="false" onchange="saveYtmServer()">
          <button type="button" class="small-btn" onclick="saveYtmServer()">Kết nối</button>
        </div>
        <p class="muted small">Nhập IP LAN (vd <code>192.168.0.5</code> hoặc <code>192.168.0.5:8765</code>) hoặc dán link Cloudflare <code>https://….trycloudflare.com</code>. Tự thêm <code>http://</code>/<code>https://</code>; lưu dùng chung cho Web UI và TFT. URL Quick Tunnel đổi sau mỗi lần khởi động lại máy chủ.</p>
      </details>
      <div class="divider"></div>
      <h3>Phát URL stream</h3>
      <form class="inline" onsubmit="playUrl(event)">
        <input name="name" placeholder="Tên stream" required>
        <input name="url" type="url" placeholder="https://…/stream.mp3" required>
        <button class="primary">Phát</button>
      </form>
    </section>

    <section class="card">
      <h2>Thẻ SD: tải lên / tải về</h2>
      <form action="/upload" method="post" enctype="multipart/form-data">
        <div class="row">
          <input name="file" type="file" accept=".mp3,.wav,.flac,.m4a,.ogg,.lrc,.jpg,.jpeg" required>
          <button class="primary">Tải lên</button>
        </div>
      </form>
      <form class="inline" onsubmit="downloadUrl(event)">
        <input name="url" type="url" placeholder="HTTPS URL file nhạc" required>
        <input name="name" placeholder="ten-bai.mp3" required>
        <button>Tải vào SD</button>
      </form>
      <p class="muted small">Cần thêm thao tác tệp? Mở tab <b>Quản lý SD</b>.</p>
    </section>
  </div>
  <footer class="muted small" style="text-align:center;padding:18px">music DIY by khaidz · Mạng nội bộ</footer>
</div>

<div id="viewManager" hidden>
  <div class="mgr-wrap">
    <section class="card storage-card">
      <div class="card-head">
        <h2>Thẻ SD</h2>
        <span class="pill" id="sdStatusPill">Đang kiểm tra…</span>
      </div>
      <div class="meter"><div id="sdMeterFill"></div></div>
      <div class="storage-line"><span id="sdUsedText">—</span><span id="sdFreeText">—</span></div>
      <div class="storage-stats" id="sdStats"></div>
      <div class="controls">
        <button type="button" id="sdUnmountBtn" onclick="unmountSd()">Ngắt an toàn</button>
        <button type="button" id="sdRemountBtn" onclick="remountSd()">Gắn lại</button>
      </div>
      <div class="muted small" id="sdBusyHint" hidden style="margin-top:8px">Đang có tác vụ tải xuống trên SD…</div>
    </section>

    <div class="card upload-panel" id="mgrUploadPanel" hidden>
      <div class="row-between">
        <b id="mgrUploadTitle">Tải tệp lên SD</b>
        <span class="muted small" id="mgrUploadSummary"></span>
      </div>
      <div id="mgrUploadItems" style="display:grid;gap:6px"></div>
      <div class="controls">
        <button type="button" class="danger" id="mgrUploadCancelBtn" onclick="cancelUploads()">Hủy tải lên</button>
        <button type="button" id="mgrUploadCloseBtn" onclick="closeUploadPanel()" hidden>Đóng</button>
      </div>
    </div>

    <section class="card mgr-toolbar">
      <div class="chips filter-chips" id="mgrFilters" role="tablist" aria-label="Lọc tệp">
        <button type="button" class="chip active" data-filter="all">Tất cả</button>
        <button type="button" class="chip" data-filter="audio">Nhạc</button>
        <button type="button" class="chip" data-filter="lrc">Lời (.lrc)</button>
        <button type="button" class="chip" data-filter="dir">Thư mục</button>
        <button type="button" class="chip" data-filter="temp">Tệp tạm (.part/.tmp)</button>
        <button type="button" class="chip" data-filter="other">Khác</button>
      </div>
      <div class="mgr-nav">
        <button type="button" class="icon-btn" id="mgrUpBtn" onclick="mgrGoUp()" title="Lên thư mục cha" aria-label="Lên thư mục cha">
          <svg viewBox="0 0 24 24" aria-hidden="true"><path d="M14 6l-6 6 6 6"/><path d="M20 6l-6 6 6 6"/></svg>
        </button>
        <div class="breadcrumb" id="mgrBreadcrumb"></div>
      </div>
      <div class="mgr-tools-row">
        <div class="search-row">
          <svg viewBox="0 0 24 24" aria-hidden="true"><circle cx="11" cy="11" r="6.5"/><path d="M16 16l4.5 4.5"/></svg>
          <input id="mgrSearch" type="search" placeholder="Tìm trong thư mục…" oninput="onMgrSearchInput()">
        </div>
        <select id="mgrSort" onchange="onMgrSortChange()" aria-label="Sắp xếp">
          <option value="name|asc">Tên A → Z</option>
          <option value="name|desc">Tên Z → A</option>
          <option value="size|desc">Dung lượng lớn → nhỏ</option>
          <option value="size|asc">Dung lượng nhỏ → lớn</option>
          <option value="type|asc">Loại tệp</option>
          <option value="newest|desc">Mới nhất</option>
        </select>
        <button type="button" class="icon-btn" id="mgrViewBtn" onclick="toggleMgrView()" title="Đổi kiểu xem" aria-label="Đổi kiểu xem"></button>
        <button type="button" id="mgrSelectBtn" onclick="toggleMgrSelectMode()">Chọn</button>
      </div>
      <div class="mgr-meta"><span id="mgrPageInfo"></span><span id="mgrBusyInfo"></span></div>
    </section>

    <div class="mgr-list" id="mgrList"></div>
  </div>
  <input type="file" id="mgrUploadInput" multiple hidden>
  <button type="button" class="fab" id="fab" onclick="openMgrFab()" title="Thêm thao tác" aria-label="Thêm thao tác">
    <svg viewBox="0 0 24 24" aria-hidden="true"><path d="M12 5v14M5 12h14"/></svg>
  </button>
  <div class="sel-bar" id="mgrSelBar" hidden>
    <span class="sel-count" id="mgrSelCount">Đã chọn 0</span>
    <button type="button" data-act="sel-all">Chọn tất cả</button>
    <button type="button" data-act="sel-none">Bỏ chọn</button>
    <button type="button" data-act="sel-move">Di chuyển</button>
    <button type="button" class="danger" data-act="sel-delete">Xóa</button>
  </div>
  <footer class="muted small" style="text-align:center;padding:18px 8px 6px">music DIY by khaidz · Quản lý tệp trên thẻ SD</footer>
</div>

<!-- Nhạc đã lưu -->
<div class="overlay sheet-overlay" id="savedOverlay" onclick="backdropClose(event,'savedOverlay')">
  <aside class="sheet drawer" role="dialog" aria-modal="true" aria-labelledby="savedTitle">
    <div class="sheet-head">
      <div style="min-width:0">
        <div class="sheet-title" id="savedTitle">Nhạc đã lưu</div>
        <div class="muted small" id="savedSummary"></div>
      </div>
      <div class="head-actions">
        <button type="button" class="icon-btn" onclick="loadSaved(false)" title="Quét lại" aria-label="Quét lại nhạc đã lưu">
          <svg viewBox="0 0 24 24" aria-hidden="true"><path d="M20 11a8 8 0 1 0-2.3 5.7"/><path d="M20 4v7h-7"/></svg>
        </button>
        <button type="button" class="icon-btn" onclick="closeSavedDrawer()" title="Đóng" aria-label="Đóng">
          <svg viewBox="0 0 24 24" aria-hidden="true"><path d="M6 6l12 12M18 6L6 18"/></svg>
        </button>
      </div>
    </div>
    <div class="saved-tools">
      <div class="search-row">
        <svg viewBox="0 0 24 24" aria-hidden="true"><circle cx="11" cy="11" r="6.5"/><path d="M16 16l4.5 4.5"/></svg>
        <input id="savedSearch" type="search" placeholder="Tìm theo tên tệp…" oninput="onSavedSearchInput()">
      </div>
      <div class="chips" id="savedFolderChips"></div>
    </div>
    <div class="sheet-body saved-list" id="savedList"></div>
  </aside>
</div>

<!-- Lưu vào SD -->
<div class="overlay sheet-overlay" id="saveOverlay" onclick="backdropClose(event,'saveOverlay')">
  <div class="sheet bottom-sheet" role="dialog" aria-modal="true" aria-labelledby="saveSheetTitle">
    <div class="sheet-head">
      <div style="min-width:0">
        <div class="sheet-title" id="saveSheetTitle">Lưu vào thẻ SD</div>
        <div class="muted small" id="saveSubtitle"></div>
      </div>
      <button type="button" class="icon-btn" onclick="closeSaveSheet()" title="Đóng" aria-label="Đóng">
        <svg viewBox="0 0 24 24" aria-hidden="true"><path d="M6 6l12 12M18 6L6 18"/></svg>
      </button>
    </div>
    <div class="sheet-body">
      <div class="field">
        <label>Nguồn phát</label>
        <div id="saveSourceCurrent"></div>
        <div id="saveSourceRecent"></div>
      </div>
      <div class="probe-box" id="saveProbeBox"></div>
      <div class="field">
        <label for="saveFilename">Tên tệp</label>
        <input id="saveFilename" type="text" autocomplete="off" spellcheck="false" maxlength="100" placeholder="ten-bai.mp3" oninput="onSaveFilenameInput()">
        <div class="hint" id="saveExtHint">Tên tệp sẽ được kiểm tra trùng trước khi lưu. Giữ phần mở rộng nhạc (.mp3, .wav, .flac, .m4a, .ogg).</div>
      </div>
      <div class="field">
        <label for="saveFolder">Thư mục đích trên SD</label>
        <select id="saveFolder" onchange="onSaveFolderChange()"></select>
      </div>
      <label class="toggle" id="saveLyricWrap"><input type="checkbox" id="saveLyric" checked> Lưu kèm lời bài hát .lrc (nếu có)</label>
      <label class="toggle" id="saveCoverWrap" hidden><input type="checkbox" id="saveCover" checked> Lưu kèm ảnh bìa .jpg (nếu có)</label>
      <div class="save-status" id="saveSheetStatus" hidden>
        <div class="save-status-main">
          <span class="save-status-text" id="saveSheetStatusText"></span>
          <span class="muted small" id="saveSheetStatusPct"></span>
        </div>
        <div class="meter thin"><div id="saveSheetStatusFill"></div></div>
      </div>
    </div>
    <div class="sheet-foot">
      <button type="button" id="saveCloseBtn" onclick="closeSaveSheet()">Đóng</button>
      <button type="button" class="danger" id="saveCancelBtn" onclick="cancelSaveJob()" hidden>Hủy</button>
      <button type="button" class="primary" id="saveConfirmBtn" onclick="confirmSaveStart()">Lưu vào SD</button>
    </div>
  </div>
</div>

<!-- Action sheet -->
<div class="overlay action-overlay" id="actionOverlay" onclick="backdropClose(event,'actionOverlay')">
  <div class="sheet action-sheet" role="dialog" aria-modal="true" aria-labelledby="actionTitle">
    <div class="action-head">
      <div class="action-title" id="actionTitle"></div>
      <div class="action-sub" id="actionSub"></div>
    </div>
    <div class="action-list" id="actionList"></div>
  </div>
</div>

<!-- Dialog -->
<div class="overlay dialog-overlay" id="dialogOverlay" onclick="backdropClose(event,'dialogOverlay')">
  <div class="dialog" role="dialog" aria-modal="true" aria-labelledby="dialogTitle">
    <div class="dialog-title" id="dialogTitle"></div>
    <div class="dialog-body" id="dialogBody"></div>
    <label class="toggle dialog-check" id="dialogCheckWrap" hidden><input type="checkbox" id="dialogCheck"><span id="dialogCheckLabel"></span></label>
    <div class="dialog-error" id="dialogError"></div>
    <div class="dialog-actions" id="dialogActions"></div>
  </div>
</div>
</div>
<script>
'use strict';
const AUDIO_EXTS = ['.mp3', '.wav', '.flac', '.m4a', '.ogg'];
const SVG = {
  check: '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M5 12.5l4.2 4.2L19 7"/></svg>',
  more: '<svg viewBox="0 0 24 24" aria-hidden="true"><circle cx="12" cy="5" r="1.4"/><circle cx="12" cy="12" r="1.4"/><circle cx="12" cy="19" r="1.4"/></svg>',
  folder: '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M3.5 7.5a2 2 0 0 1 2-2h4l2 2.2h7a2 2 0 0 1 2 2v8.8a2 2 0 0 1-2 2h-13a2 2 0 0 1-2-2z"/></svg>',
  audio: '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M9 17.5V6l9-2v11.5"/><circle cx="6.5" cy="17.5" r="2.5"/><circle cx="15.5" cy="15.5" r="2.5"/></svg>',
  lrc: '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M6 4.5h9l3.5 3.5v11.5H6z"/><path d="M15 4.5V8h3.5M9 12h6M9 15.5h4"/></svg>',
  text: '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M6 4.5h9l3.5 3.5v11.5H6z"/><path d="M15 4.5V8h3.5M9 12h6M9 15.5h6"/></svg>',
  other: '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M6 4.5h9l3.5 3.5v11.5H6z"/><path d="M15 4.5V8h3.5"/></svg>',
  temp: '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M7 4.5h7.5L18 8v11.5H7z"/><path d="M10 12.5l4 4m0-4l-4 4"/></svg>',
  play: '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M8 5.5v13l10-6.5z"/></svg>',
  download: '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M12 4v11m0 0l-4-4m4 4l4-4M5 19.5h14"/></svg>',
  edit: '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M5 19l1-4.5L16.5 4l3.5 3.5L9.5 18z"/><path d="M14.5 6l3.5 3.5"/></svg>',
  move: '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M4 7.5a2 2 0 0 1 2-2h4l2 2h6a2 2 0 0 1 2 2v8a2 2 0 0 1-2 2H6a2 2 0 0 1-2-2z"/><path d="M9.5 13h6m0 0l-2.4-2.4M15.5 13l-2.4 2.4"/></svg>',
  copy: '<svg viewBox="0 0 24 24" aria-hidden="true"><rect x="8" y="8" width="11" height="12" rx="2"/><path d="M5 16V6a2 2 0 0 1 2-2h9"/></svg>',
  info: '<svg viewBox="0 0 24 24" aria-hidden="true"><circle cx="12" cy="12" r="8.5"/><path d="M12 11v6M12 7.5v.5"/></svg>',
  trash: '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M5 7h14M9 7V4.5h6V7M7 7l1 13h8l1-13M10 11v5.5M14 11v5.5"/></svg>',
  refresh: '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M20 11a8 8 0 1 0-2.3 5.7"/><path d="M20 4v7h-7"/></svg>',
  upload: '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M12 16V5m0 0L8 9m4-4l4 4M5 19.5h14"/></svg>',
  plus: '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M12 5v14M5 12h14"/></svg>',
  clean: '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M6 19h12M8 19l1-8h6l1 8M10 11V5h4v6M9 15h6"/></svg>',
  list: '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M8 6h12M8 12h12M8 18h12"/><circle cx="4" cy="6" r="1"/><circle cx="4" cy="12" r="1"/><circle cx="4" cy="18" r="1"/></svg>',
  grid: '<svg viewBox="0 0 24 24" aria-hidden="true"><rect x="4" y="4" width="6.5" height="6.5" rx="1.5"/><rect x="13.5" y="4" width="6.5" height="6.5" rx="1.5"/><rect x="4" y="13.5" width="6.5" height="6.5" rx="1.5"/><rect x="13.5" y="13.5" width="6.5" height="6.5" rx="1.5"/></svg>',
  warn: '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M12 4l9 15.5H3z"/><path d="M12 10v4.5M12 17v.4"/></svg>',
  sd: '<svg viewBox="0 0 24 24" aria-hidden="true"><rect x="5" y="2.5" width="14" height="19" rx="2.5"/><path d="M5 7.2h4.3v4.1H5"/></svg>',
  link: '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M10 14a4 4 0 0 0 5.7 0l3-3a4 4 0 0 0-5.7-5.7l-1.4 1.4"/><path d="M14 10a4 4 0 0 0-5.7 0l-3 3a4 4 0 0 0 5.7 5.7l1.4-1.4"/></svg>'
};
const $ = id => document.getElementById(id);
function esc(v) {
  return String(v == null ? '' : v).replace(/[&<>"']/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
}
function fmtBytes(n) {
  n = Number(n) || 0;
  if (n < 1024) return n + ' B';
  const kb = n / 1024;
  if (kb < 1024) return (kb >= 100 ? kb.toFixed(0) : kb.toFixed(1)) + ' KB';
  const mb = kb / 1024;
  if (mb < 1024) return (mb >= 100 ? mb.toFixed(0) : mb.toFixed(1)) + ' MB';
  return (mb / 1024).toFixed(2) + ' GB';
}
function fmtDate(unix) {
  if (!unix) return '—';
  const d = new Date(Number(unix) * 1000);
  if (isNaN(d.getTime()) || d.getUTCFullYear() < 2020) return '—';
  return d.toLocaleString('vi-VN');
}
function pad2(v) { return String(v).padStart(2, '0'); }
function baseName(p) { p = String(p || ''); const s = p.replace(/\/+$/, ''); const i = s.lastIndexOf('/'); return i >= 0 ? s.substring(i + 1) : s; }
function parentPath(p) { p = String(p || '/'); if (p === '/' || !p) return '/'; p = p.replace(/\/+$/, ''); const i = p.lastIndexOf('/'); return i <= 0 ? '/' : p.substring(0, i); }
function extLower(name) { const n = String(name || ''); const i = n.lastIndexOf('.'); return i > 0 ? n.substring(i).toLowerCase() : ''; }
const state = {
  view: 'control', pollBusy: false, pollFails: 0, lastState: null, toastTimer: null,
  libraryVersion: -1, tracks: [], savedSummaryVersion: -1, savedCount: 0,
  wifiScanTimer: null, legacyPollTimer: null,
  saved: { open: false, items: [], folders: [], total: 0, folder: '', q: '', mounted: false, busy: false, loadSeq: 0, searchTimer: null, scanTimer: null, prevFolder: undefined },
  mgr: {
    path: '/', parent: '/', filter: 'all', sort: 'name', order: 'asc', q: '', viewMode: 'list',
    entries: [], total: 0, offset: 0, limit: 48, hasMore: false, selected: new Set(),
    selectMode: false, busy: false, loadingMore: false, loadSeq: 0, searchTimer: null,
    longPressTimer: null, longPressFired: false, pointerEntry: null, storageDrawing: false, lastTrackPath: ''
  },
  uploads: { active: false, aborted: false, queue: [], results: [], xhr: null, current: -1, total: 0, done: 0, saved: 0, failed: 0 },
  save: {
    open: false, busy: false, active: false, polling: false, opts: null, folders: [],
    source: null, probe: null, probeToken: 0, probeTimer: null, probeId: 0, openSeq: 0, supported: false,
    check: null, checkToken: 0, checkTimer: null, filenameTouched: false, locked: false,
    status: null, hideBarTimer: null, submitLock: false, ext: '.mp3', override: null
  },
  ytm: { items: [], tab: 'trending', query: '', kind: 'feed', arg: 'trending', page: 0, hasMore: false, seq: 0, playSeq: 0, loaded: false, loading: false, loadingMore: false, activeId: '', queue: { active: false, index: -1, id: '', sawPlaying: false, timer: null } }
};
function toast(msg, ms) {
  const el = $('toast');
  el.textContent = msg;
  el.style.display = 'block';
  clearTimeout(state.toastTimer);
  state.toastTimer = setTimeout(() => { el.style.display = 'none'; }, ms || 2800);
}
async function api(url, opts) {
  opts = opts || {};
  const ctrl = new AbortController();
  const timeoutMs = opts.timeoutMs || 25000;
  const timer = setTimeout(() => ctrl.abort(), timeoutMs);
  try {
    const res = await fetch(url, Object.assign({}, opts, { signal: ctrl.signal, cache: 'no-store' }));
    const text = await res.text();
    let data = null;
    try { data = text ? JSON.parse(text) : {}; } catch (_) { data = null; }
    if (!res.ok) {
      const msg = (data && (data.message || data.error)) || (text && text.length < 220 ? text : '') || ('Lỗi HTTP ' + res.status);
      const err = new Error(msg);
      err.status = res.status; err.data = data; throw err;
    }
    if (data === null) throw new Error('Phản hồi không hợp lệ từ thiết bị.');
    return data;
  } catch (e) {
    if (e.name === 'AbortError') throw new Error('Hết thời gian kết nối với thiết bị.');
    throw e;
  } finally { clearTimeout(timer); }
}
function apiGet(url, timeoutMs) { return api(url, timeoutMs ? { timeoutMs } : undefined); }
function apiPost(url, params, timeoutMs) {
  const body = new URLSearchParams();
  Object.keys(params || {}).forEach(k => { if (params[k] !== undefined && params[k] !== null) body.append(k, String(params[k])); });
  return api(url, { method: 'POST', headers: { 'Content-Type': 'application/x-www-form-urlencoded; charset=UTF-8' }, body: body.toString(), timeoutMs: timeoutMs || 25000 });
}
function syncBodyLock() {
  const openOverlay = document.querySelector('.overlay.show');
  document.body.classList.toggle('no-scroll', !!openOverlay);
}
function closeActionSheet() { $('actionOverlay').classList.remove('show'); syncBodyLock(); }
let actionSheetBusy = false;
function openActionSheet(title, subtitle, actions) {
  $('actionTitle').textContent = title || '';
  $('actionSub').textContent = subtitle || '';
  const list = $('actionList');
  list.innerHTML = '';
  (actions || []).forEach(a => {
    if (!a || a.hidden) return;
    const b = document.createElement('button');
    b.type = 'button';
    b.className = 'action-btn' + (a.danger ? ' danger' : '');
    b.disabled = !!a.disabled;
    b.innerHTML = (a.icon ? '<span style="display:inline-flex;width:22px;height:22px;flex:none">' + a.icon + '</span>' : '') + '<span>' + esc(a.label) + '</span>';
    b.addEventListener('click', async () => {
      if (a.disabled || actionSheetBusy) return;
      actionSheetBusy = true;
      closeActionSheet();
      try {
        if (a.onClick) { try { await a.onClick(); } catch (e) { toast(e.message || String(e)); } }
      } finally {
        actionSheetBusy = false;
      }
    });
    list.appendChild(b);
  });
  $('actionOverlay').classList.add('show');
  syncBodyLock();
}
let dialogState = null;
function cancelDialog() { finishDialog(null); }
function finishDialog(val) {
  $('dialogOverlay').classList.remove('show');
  syncBodyLock();
  const ds = dialogState;
  dialogState = null;
  if (ds) ds.resolve(val);
}
function showDialog(opts) {
  if (dialogState) finishDialog(null);
  return new Promise(resolve => {
    dialogState = { resolve: resolve };
    $('dialogTitle').textContent = opts.title || '';
    const body = $('dialogBody');
    body.innerHTML = opts.body || '';
    if (opts.input) {
      const wrap = document.createElement('div'); wrap.className = 'field'; wrap.style.marginTop = '4px';
      const lab = document.createElement('label'); lab.textContent = opts.input.label || ''; lab.setAttribute('for', 'dialogInput');
      const inp = document.createElement('input'); inp.type = 'text'; inp.id = 'dialogInput';
      inp.value = opts.input.value || '';
      inp.placeholder = opts.input.placeholder || '';
      inp.autocomplete = 'off'; inp.spellcheck = false;
      inp.maxLength = opts.input.maxlength || 100;
      wrap.appendChild(lab); wrap.appendChild(inp); body.appendChild(wrap);
      if (opts.input.hint) { const h = document.createElement('div'); h.className = 'hint'; h.style.marginTop = '8px'; h.textContent = opts.input.hint; body.appendChild(h); }
    }
    if (opts.select) {
      const wrap = document.createElement('div'); wrap.className = 'field'; wrap.style.marginTop = '4px';
      const lab = document.createElement('label'); lab.textContent = opts.select.label || ''; lab.setAttribute('for', 'dialogSelect');
      const sel = document.createElement('select'); sel.id = 'dialogSelect';
      (opts.select.options || []).forEach(o => {
        const op = document.createElement('option'); op.value = o.value; op.textContent = o.label; sel.appendChild(op);
      });
      if (opts.select.value !== undefined) sel.value = opts.select.value;
      wrap.appendChild(lab); wrap.appendChild(sel); body.appendChild(wrap);
    }
    const checkWrap = $('dialogCheckWrap');
    if (opts.checkbox) {
      checkWrap.hidden = false; $('dialogCheckLabel').textContent = opts.checkbox.label || '';
      $('dialogCheck').checked = opts.checkbox.checked !== false;
    } else { checkWrap.hidden = true; $('dialogCheck').checked = false; }
    $('dialogError').textContent = opts.error || '';
    const actionsEl = $('dialogActions');
    actionsEl.innerHTML = '';
    const ctx = {
      input: $('dialogInput'), select: $('dialogSelect'), check: $('dialogCheck'),
      checkboxVisible: !checkWrap.hidden,
      setError: msg => { $('dialogError').textContent = msg || ''; }
    };
    const actions = opts.actions || [{ label: 'Đóng', cls: '' }];
    actions.forEach((act, idx) => {
      const b = document.createElement('button');
      b.type = 'button'; b.className = act.cls || ''; b.textContent = act.label || '';
      if (act.id) b.id = act.id;
      if (act.primary) b.classList.add('primary');
      b.addEventListener('click', async () => {
        $('dialogError').textContent = '';
        if (dialogState && dialogState.busy) return;
        if (act.onClick) {
          dialogState.busy = true;
          b.disabled = true;
          try {
            const res = await act.onClick(ctx);
            b.disabled = false;
            if (res === false) { dialogState.busy = false; return; }
            finishDialog(res === undefined ? false : res);
          } catch (e) {
            b.disabled = false;
            dialogState.busy = false;
            $('dialogError').textContent = e.message || String(e);
          }
        } else finishDialog(act.value === undefined ? false : act.value);
      });
      actionsEl.appendChild(b);
    });
    $('dialogOverlay').classList.add('show');
    syncBodyLock();
    const inp = $('dialogInput');
    if (inp) {
      setTimeout(() => { inp.focus(); inp.select(); }, 60);
      inp.addEventListener('keydown', e => {
        if (e.key === 'Enter') {
          e.preventDefault();
          const primary = actionsEl.querySelector('button.primary') || actionsEl.querySelector('button:last-child');
          if (primary) primary.click();
        }
      });
    } else {
      const sel = $('dialogSelect');
      if (sel) setTimeout(() => sel.focus(), 60);
    }
  });
}
function backdropClose(e, id) {
  if (!e || e.target.id !== id) return;
  if (dialogState && dialogState.busy) return;
  if (id === 'dialogOverlay') cancelDialog();
  else if (id === 'actionOverlay') closeActionSheet();
  else if (id === 'savedOverlay') closeSavedDrawer();
  else if (id === 'saveOverlay') closeSaveSheet();
}
function switchView(view) {
  state.view = view === 'manager' ? 'manager' : 'control';
  $('viewControl').hidden = state.view !== 'control';
  $('viewManager').hidden = state.view !== 'manager';
  $('tabControl').classList.toggle('active', state.view === 'control');
  $('tabManager').classList.toggle('active', state.view === 'manager');
  if (state.view === 'manager') refreshManager();
}
function renderTracks(s) {
  const list = $('tracks');
  if (!state.tracks.length) {
    list.innerHTML = '<div class="muted small">' + (s && s.sd ? 'Thẻ SD chưa có bài nhạc nào được hỗ trợ.' : 'Chưa có thẻ SD hoặc chưa quét thư viện.') + '</div>';
    return;
  }
  const playingIdx = s && s.playing && !s.radio ? s.trackIndex : -1;
  list.innerHTML = state.tracks.map((t, i) => {
    const isCur = i === playingIdx;
    return '<div class="item"' + (isCur ? ' style="border-color:#24614f"' : '') + '><span>' + (i + 1) + '. ' + esc(t.name) +
      (isCur ? ' <span class="tag lrc">Đang phát</span>' : '') +
      '</span><button type="button" data-track-play="' + i + '" aria-label="Phát ' + esc(t.name) + '">Phát</button></div>';
  }).join('');
  $('tracks').setAttribute('data-playing', String(playingIdx));
  $('tracks').setAttribute('data-rendered-ver', String(state.libraryVersion));
}
async function loadTracks(s) {
  const ver = s ? s.libraryVersion : undefined;
  try {
    const data = await apiGet('/api/tracks', 15000);
    state.tracks = Array.isArray(data.tracks) ? data.tracks : [];
    state.libraryVersion = data.libraryVersion !== undefined ? data.libraryVersion : (ver !== undefined ? ver : state.libraryVersion);
    renderTracks(state.lastState || s);
  } catch (e) {
    // Keep the previous list on a transient network error.
  }
}
async function playTrackAt(index) {
  try {
    await cmd('play', { index: index });
  } catch (_) {}
}
function fmtPlayTime(sec) {
  const total = Math.max(0, Math.floor(Number(sec) || 0));
  const h = Math.floor(total / 3600), m = Math.floor((total % 3600) / 60), r = total % 60;
  return h > 0 ? (h + ':' + String(m).padStart(2, '0') + ':' + String(r).padStart(2, '0')) : (m + ':' + String(r).padStart(2, '0'));
}
function renderPlaybackProgress(s) {
  const box = $('npProgress');
  if (!box) return;
  const pos = Number(s && s.position) || 0;
  const dur = Number(s && s.duration) || 0;
  const show = !!(s && s.playing && dur > 0);
  box.hidden = !show;
  if (!show) return;
  let ratio = (s && s.progress !== undefined) ? Number(s.progress) : (dur > 0 ? pos / dur : 0);
  if (!isFinite(ratio)) ratio = 0;
  ratio = Math.max(0, Math.min(1, ratio));
  const fill = $('npProgressFill');
  if (fill) {
    fill.style.transition = s.paused ? 'none' : 'width 1.4s linear';
    fill.style.width = (ratio * 100).toFixed(1) + '%';
  }
  const posEl = $('npPosition'), durEl = $('npDuration');
  if (posEl) posEl.textContent = fmtPlayTime(pos);
  if (durEl) durEl.textContent = fmtPlayTime(dur);
}
function renderState(s) {
  if (!s) return;
  $('status').textContent = (s.wifiConnected ? (s.ssid || 'Wi-Fi') + ' · ' : 'Chưa có Wi-Fi · ') +
    'IP ' + (s.ip || '—') + ' · ' + (s.time || '--:--') + (s.sd ? ' · SD sẵn sàng' : ' · Chưa có SD');
  $('title').textContent = s.title || 'Chưa phát nhạc';
  $('artist').textContent = s.artist || (s.radio ? 'Radio / luồng trực tuyến' : '');
  $('playState').textContent = (s.playing ? (s.paused ? 'Tạm dừng' : 'Đang phát') : 'Chưa phát') + ' · ' +
    (s.radio ? 'Radio / luồng trực tuyến' : 'Thẻ SD') + ' · ' + (s.trackCount || 0) + ' bài' +
    (s.downloading ? ' · Đang tải xuống' : '');
  let hint = '';
  if (s.radio && s.sourceUrl) hint = 'Nguồn: ' + s.sourceUrl;
  else if (!s.radio && s.playing && s.trackPath) hint = 'Tệp SD: ' + s.trackPath;
  const hintEl = $('playerSourceHint');
  hintEl.hidden = !hint;
  if (hint) hintEl.textContent = hint;
  renderPlaybackProgress(s);

  $('playButton').textContent = s.playing ? (s.paused ? '▶ Tiếp tục' : '⏸ Tạm dừng') : '▶ Phát / tạm dừng';
  $('muteButton').textContent = s.muted ? 'Bật tiếng' : 'Tắt tiếng';
  const volume = $('volume');
  volume.max = String(s.volumeMax || 14);
  if (document.activeElement !== volume) volume.value = String(s.volume || 0);

  const cover = $('coverImage');
  const showCover = !!(s.cover && s.playing && !s.radio && s.trackCount > 0);
  if (!showCover) {
    cover.style.display = 'none';
    cover.dataset.key = '';
  } else {
    const key = [s.coverVersion || 0, s.trackPath || '', s.trackIndex || 0].join('|');
    if (cover.dataset.key !== key) {
      cover.dataset.key = key;
      cover.src = '/cover?v=' + encodeURIComponent(String(s.coverVersion || 0)) + '&t=' + encodeURIComponent(String(s.trackPath || s.trackIndex || ''));
      cover.style.display = 'block';
    }
  }

  const setVal = (id, v) => { const el = $(id); if (el && document.activeElement !== el) el.value = String(v); };
  setVal('theme', s.theme); setVal('brightness', s.brightness); setVal('scale', s.scale);
  setVal('align', s.align); setVal('lyrColor', s.lyrColor); setVal('layout', s.layout); setVal('offset', s.offset);
  setVal('lyricFont', s.lyrFont); setVal('lyricColorMode', s.lyrColorMode); setVal('lyricColor2', s.lyrColor2);
  setVal('lyricAppear', s.lyrAppear); setVal('lyricDisappear', s.lyrDisappear); setVal('lyricMotion', s.lyrMotion);
  setVal('lyricSpacing', s.lyrSpacing); setVal('lyricMaxChars', s.lyrMaxChars);
  setVal('screenTimeout', s.screenTimeout !== undefined ? s.screenTimeout : 60);
  setVal('findMode', s.findMode !== undefined ? s.findMode : 0);
  setVal('barkServer', s.barkServer || 'https://api.day.app');
  const setChk = (id, v) => { const el = $(id); if (el) el.checked = !!v; };
  setChk('coverToggle', s.cover); setChk('lyricsToggle', s.lyrics); setChk('scroll', s.scroll);
  setChk('lyricUppercase', s.lyrUpper);
  setChk('caffeineToggle', s.caffeine); setChk('lyricAwakeToggle', s.lyricAwake);
  setChk('bleToggle', s.bleEnabled); setChk('ancsToggle', s.ancsEnabled); setChk('amsToggle', s.amsEnabled);
  setChk('barkEnabledToggle', s.barkEnabled); setChk('bleBoostToggle', s.bleMediaBoost);
  setChk('findBeepToggle', s.findBeep);

  // iPhone companion status (BLE / ANCS / AMS) and Find My status.
  const bleOn = !!s.bleEnabled, bleConn = !!s.bleConnected, bleReady = !!s.bleLinkReady;
  const blePill = $('blePill'), bleInfo = $('bleInfo');
  if (blePill) {
    let label = 'Tắt', cls = 'bad';
    if (bleOn) {
      if (bleReady) { label = 'Đã kết nối'; cls = 'ok'; }
      else if (bleConn) { label = 'Đang bảo mật'; cls = 'warn'; }
      else if (s.bleAdvertising) { label = 'Đang chờ ghép nối'; cls = 'blue'; }
      else { label = 'Đang khởi động'; cls = 'warn'; }
    } else if (s.bleOnDemand) { label = 'Tạm bật (tìm iPhone)'; cls = 'warn'; }
    blePill.textContent = label;
    blePill.className = 'pill ' + cls;
  }
  if (bleInfo) {
    const parts = [];
    parts.push(bleOn ? (bleReady ? 'BLE kết nối, HID sẵn sàng' : (bleConn ? 'BLE đã kết nối, đang xác thực/bật HID' : 'BLE đang quảng bá chờ iPhone')) : (s.bleOnDemand ? 'BLE đang bật tạm để tìm iPhone' : 'BLE đang tắt'));
    parts.push('ANCS ' + (s.bleAncsReady ? 'sẵn sàng' : (s.ancsEnabled ? 'chưa sẵn sàng' : 'tắt')));
    parts.push('AMS ' + (s.amsEnabled ? (s.bleAmsReady ? 'sẵn sàng' : 'đang chờ') : 'tắt'));
    parts.push('Thông báo: ' + (s.notificationCount || 0) + ' (' + (s.unreadCount || 0) + ' chưa đọc)');
    if (s.incomingCall) parts.push('Cuộc gọi đến: ' + (s.incomingCaller || 'iPhone'));
    bleInfo.textContent = parts.join(' · ');
  }
  const barkReady = !!(s.barkEnabled && s.barkConfigured);
  const findPill = $('findPill'), findInfo = $('findInfo'), barkInfo = $('barkInfo');
  if (findPill) {
    let label = 'Chưa cấu hình', cls = 'warn';
    if (barkReady) { label = 'Bark sẵn sàng'; cls = 'ok'; }
    else if (s.barkEnabled) { label = 'Thiếu Bark key'; cls = 'bad'; }
    else if (s.findMode === 2 || s.bleEnabled) { label = 'BLE'; cls = 'blue'; }
    else if (s.findMode === 1) { label = 'Bark đang tắt'; cls = 'warn'; }
    else { label = 'Auto'; cls = 'blue'; }
    findPill.textContent = label;
    findPill.className = 'pill ' + cls;
  }
  if (findInfo) {
    const modeLabel = s.findMode === 1 ? 'Chỉ Bark' : (s.findMode === 2 ? 'Chỉ BLE' : 'Auto');
    const parts = ['Chế độ: ' + modeLabel];
    parts.push(bleReady ? 'BLE sẵn sàng gửi phím tìm iPhone' : (s.bleEnabled ? 'BLE chưa sẵn sàng' : 'BLE đang tắt (sẽ bật tạm 18 giây khi tìm)'));
    parts.push(s.displayAsleep ? 'Màn hình đang tắt' : 'Màn hình đang bật');
    findInfo.textContent = parts.join(' · ');
  }
  if (barkInfo) {
    let line;
    if (!s.barkConfigured) line = 'Chưa cấu hình Bark: nhập máy chủ và key rồi bấm Lưu key.';
    else line = 'Bark đã cấu hình trên ' + (s.barkServer || 'https://api.day.app') + ' (key đã lưu, không hiển thị lại).';
    if (s.barkEnabled && !s.barkConfigured) line = 'Bark đang bật nhưng thiếu key: nhập key để dùng Critical Alert.';
    if (s.barkBusy) line += ' Đang gửi Critical Alert…';
    else if (Number(s.barkLastHttp) > 0) line += s.barkLastOk ? (' Lần gửi gần nhất: thành công (HTTP ' + s.barkLastHttp + ').') : (' Lần gửi gần nhất: lỗi (HTTP ' + s.barkLastHttp + ').');
    barkInfo.textContent = line;
  }

  const wifi = 'IP ' + (s.ip || '—') + ' · ' + (s.wifiConnected
    ? 'Đã kết nối ' + (s.ssid || 'Wi-Fi') + ' (' + s.rssi + ' dBm)'
    : 'Chưa kết nối Wi-Fi') + (s.ap ? ' · Hotspot ' + (s.apName || 'CBI-Music') : '');
  const memParts = [];
  if (typeof s.heapFree === 'number') memParts.push('RAM ' + fmtBytes(s.heapFree) + '/' + fmtBytes(s.heapTotal || 0));
  if (typeof s.psramFree === 'number') memParts.push('PSRAM ' + fmtBytes(s.psramFree) + '/' + fmtBytes(s.psramTotal || 0));
  $('wifiInfo').textContent = wifi + (memParts.length ? ' · ' + memParts.join(' · ') : '');

  const savedArr = Array.isArray(s.saved) ? s.saved : [];
  const sig = JSON.stringify(savedArr);
  if (state.savedWifiSig !== sig) {
    state.savedWifiSig = sig;
    const box = $('saved');
    if (!savedArr.length) box.innerHTML = '<div class="muted small">Chưa lưu mạng Wi-Fi nào.</div>';
    else box.innerHTML = savedArr.map((w, i) =>
      '<div class="item"><span>' + esc(w.ssid || '') + (w.current ? ' <span class="tag lrc">Đang kết nối</span>' : '') +
      '</span><span style="display:flex;gap:6px;flex:none">' +
      '<button type="button" class="small-btn" data-wifi-connect="' + i + '">Kết nối</button>' +
      '<button type="button" class="small-btn danger" data-wifi-del="' + i + '" aria-label="Xóa mạng đã lưu">Xóa</button>' +
      '</span></div>').join('');
  }

  $('sdInfo').textContent = s.sd
    ? 'Đã gắn thẻ SD · ' + (s.trackCount || 0) + ' bài trong thư viện' + (s.downloading ? ' · đang có tác vụ tải xuống' : '')
    : 'Chưa gắn thẻ SD hoặc thẻ đang bị ngắt.';

  const busyHint = $('sdBusyHint');
  if (busyHint) busyHint.hidden = !(s.downloading || state.uploads.active);

  const ytmSrv = $('ytmServer');
  if (ytmSrv && s.ytmServer && ytmSrv.dataset.dirty !== '1' && document.activeElement !== ytmSrv) {
    if (ytmSrv.value !== s.ytmServer) ytmSrv.value = s.ytmServer;
  }
  if (typeof ytmEnsureLoaded === 'function') ytmEnsureLoaded();
  if (typeof ytmHandleState === 'function') ytmHandleState(s);

  const curTrackPath = s.trackPath || '';
  if (state.view === 'manager' && state.mgr.lastTrackPath !== curTrackPath) {
    state.mgr.lastTrackPath = curTrackPath;
    renderMgrList();
  }
  const ver = s.libraryVersion;
  if (ver !== state.libraryVersion) loadTracks(s);
  else {
    const list = $('tracks');
    if (list.children.length && state.tracks.length && list.getAttribute('data-rendered-ver') !== String(ver)) {
      renderTracks(s);
      list.setAttribute('data-rendered-ver', String(ver));
    } else if (list.getAttribute('data-playing') !== String(s.playing && !s.radio ? s.trackIndex : -1)) {
      renderTracks(s);
      list.setAttribute('data-rendered-ver', String(ver));
    }
  }
  if (ver !== state.savedSummaryVersion) {
    if (state.saved.open) loadSaved(false);
    else refreshSavedSummary();
  }
}
async function pollState() {
  if (state.pollBusy) return;
  state.pollBusy = true;
  try {
    const s = await apiGet('/api/state', 12000);
    state.pollFails = 0;
    state.lastState = s;
    renderState(s);
  } catch (e) {
    state.pollFails = (state.pollFails || 0) + 1;
    // A single slow poll (e.g. while switching tracks) is not a lost connection.
    if (state.pollFails >= 3) $('status').textContent = 'Mất kết nối thiết bị · đang thử lại…';
  } finally { state.pollBusy = false; }
}
async function cmd(action, extra) {
  const params = Object.assign({ action: action }, extra || {});
  try {
    await apiPost('/api/control', params, 20000);
    setTimeout(pollState, 120);
  } catch (e) {
    toast(e.message || 'Không thực hiện được lệnh.', 4500);
    setTimeout(pollState, 150);
    throw e;
  }
}
async function resetBlePairing() {
  if (!confirm('Xóa toàn bộ ghép nối BLE trên máy? iPhone sẽ cần ghép nối lại từ đầu.')) return;
  try {
    await cmd('ble_reset_pair');
    toast('Đã xóa ghép nối BLE. Hãy ghép nối lại iPhone nếu cần.', 4200);
  } catch (_) {}
}
async function runFindIphone() {
  try {
    await cmd('find_iphone');
    toast('Đã gửi yêu cầu tìm iPhone.', 3200);
  } catch (_) {}
}
async function findPlayer() {
  try {
    await cmd('find');
    toast('ESP32 đang phát tín hiệu tìm máy (nháy đèn + bíp nhẹ nếu có tai nghe).', 3600);
  } catch (_) {}
}
async function saveBarkServer() {
  const el = $('barkServer');
  if (!el) return;
  const server = (el.value || '').trim();
  if (!server) { toast('Nhập máy chủ Bark, ví dụ https://api.day.app'); return; }
  try {
    await cmd('bark', { server: server });
    el.blur();
    toast('Đã lưu máy chủ Bark.', 2200);
  } catch (_) {}
}
async function saveBarkKey() {
  const el = $('barkKey');
  if (!el) return;
  const key = (el.value || '').trim();
  if (!key) { toast('Nhập Bark key mới.'); return; }
  try {
    await cmd('bark', { key: key });
    el.value = '';
    el.blur();
    toast('Đã lưu Bark key vào NVS (không hiển thị lại).', 3200);
  } catch (_) {}
}
let savedSummaryBusy = false;
let savedSummaryTimer = null;
async function refreshSavedSummary(force) {
  if (savedSummaryBusy) return;
  if (!force && state.saved.open) return;
  savedSummaryBusy = true;
  try {
    const data = await apiGet('/api/saved', 20000);
    const items = Array.isArray(data.items) ? data.items : [];
    state.savedCount = items.length;
    const badge = $('savedBadge');
    badge.hidden = state.savedCount <= 0;
    badge.textContent = String(state.savedCount);
    if (data.scanning) {
      clearTimeout(savedSummaryTimer);
      savedSummaryTimer = setTimeout(() => { if (!document.hidden) refreshSavedSummary(true); }, 700);
      return;
    }
    state.savedSummaryVersion = state.lastState ? state.lastState.libraryVersion : state.savedSummaryVersion;
  } catch (e) {
    // badge is optional; keep the last value
  } finally { savedSummaryBusy = false; }
}
function scanWifi() {
  clearInterval(state.wifiScanTimer);
  $('scanResults').innerHTML = '<div class="muted small">Đang quét Wi-Fi…</div>';
  apiGet('/api/scan', 10000).then(() => {
    let tries = 0;
    const tick = async () => {
      tries++;
      try {
        const data = await apiGet('/api/scan_results', 10000);
        if (!Array.isArray(data) && data && data.pending) {
          if (tries > 22) { clearInterval(state.wifiScanTimer); $('scanResults').innerHTML = '<div class="muted small">Quét quá lâu, thử lại.</div>'; }
          return;
        }
        clearInterval(state.wifiScanTimer);
        renderScanResults(Array.isArray(data) ? data : (data && data.networks) || []);
      } catch (e) {
        clearInterval(state.wifiScanTimer);
        $('scanResults').innerHTML = '<div class="muted small">Lỗi quét Wi-Fi: ' + esc(e.message) + '</div>';
      }
    };
    state.wifiScanTimer = setInterval(tick, 1200);
    tick();
  }).catch(e => { $('scanResults').innerHTML = '<div class="muted small">' + esc(e.message) + '</div>'; });
}
function renderScanResults(list) {
  const box = $('scanResults');
  if (!list.length) { box.innerHTML = '<div class="muted small">Không tìm thấy mạng Wi-Fi nào.</div>'; return; }
  box.innerHTML = list.map((n, i) => {
    const ssid = String(n.ssid || '');
    return '<div class="item"><span>' + esc(ssid || '(ẩn)') + ' <span class="muted small">' + (n.rssi || 0) + ' dBm' +
      (n.open ? ' · mở' : ' · có mật khẩu') + '</span></span>' +
      '<button type="button" data-scan-index="' + i + '"' + (!ssid ? ' disabled' : '') + '>Chọn</button></div>';
  }).join('');
  box._scanList = list;
}
function connectWifi(event) {
  event.preventDefault();
  const form = event.target;
  const ssid = (form.elements.ssid.value || '').trim();
  const password = form.elements.password.value || '';
  if (!ssid) { toast('Nhập tên Wi-Fi (SSID).'); return; }
  apiPost('/api/control', { action: 'wifi', ssid: ssid, password: password }, 15000).then(() => {
    form.elements.password.value = '';
    toast('Đã gửi yêu cầu kết nối. Thiết bị sẽ kết nối và khởi động lại.', 5000);
  }).catch(e => toast(e.message || 'Không gửi được yêu cầu.', 5000));
}
function playUrl(event) {
  event.preventDefault();
  const form = event.target;
  const url = (form.elements.url.value || '').trim();
  const name = (form.elements.name.value || '').trim();
  if (!/^https?:\/\//i.test(url)) { toast('URL phải bắt đầu bằng http:// hoặc https://'); return; }
  cmd('url', { url: url, name: name || 'Radio stream' }).then(() => {
    toast('Đang phát luồng trực tuyến…');
    form.elements.url.value = '';
  }).catch(() => {});
}
function downloadUrl(event) {
  event.preventDefault();
  const form = event.target;
  const url = (form.elements.url.value || '').trim();
  const name = (form.elements.name.value || '').trim();
  if (!/^https:\/\//i.test(url)) { toast('Cần URL HTTPS tới tệp nhạc.'); return; }
  if (!name) { toast('Nhập tên tệp lưu vào SD.'); return; }
  apiPost('/api/download', { url: url, name: name }, 20000).then(res => {
    toast('Đang tải vào SD…', 120000);
    form.elements.url.value = '';
    pollLegacyDownload(res.id);
  }).catch(e => toast(e.message || 'Không bắt đầu được tải xuống.', 5000));
}
function pollLegacyDownload(id) {
  clearInterval(state.legacyPollTimer);
  let ticks = 0;
  const tick = async () => {
    ticks++;
    try {
      const job = await apiGet('/api/job?id=' + encodeURIComponent(id), 10000);
      if (job.state === 'done') {
        clearInterval(state.legacyPollTimer); state.legacyPollTimer = null;
        toast('Đã tải vào SD: ' + (job.message || 'hoàn tất'), 4500);
        pollState(); refreshSavedSummary(true);
        if (state.view === 'manager') refreshManager();
      } else if (job.state === 'error') {
        clearInterval(state.legacyPollTimer); state.legacyPollTimer = null;
        toast('Tải thất bại: ' + (job.message || 'lỗi không rõ'), 6500);
      } else if (ticks > 240) {
        clearInterval(state.legacyPollTimer); state.legacyPollTimer = null;
        toast('Tác vụ tải xuống mất quá lâu.', 5000);
      } else if (ticks % 4 === 0) {
        toast('Đang tải xuống SD…', 120000);
      }
    } catch (e) {
      clearInterval(state.legacyPollTimer); state.legacyPollTimer = null;
      toast(e.message || 'Mất kết nối khi theo dõi tải xuống.', 5000);
    }
  };
  state.legacyPollTimer = setInterval(tick, 1500);
  tick();
}
function emptyStateHtml(icon, title, text, buttonsHtml) {
  return '<div class="empty-state"><div class="empty-ico">' + (icon || SVG.sd) + '</div><strong>' + esc(title || '') + '</strong>' +
    (text ? '<div class="small">' + esc(text) + '</div>' : '') +
    (buttonsHtml ? '<div class="controls">' + buttonsHtml + '</div>' : '') + '</div>';
}
function openSavedDrawer() {
  state.saved.open = true;
  $('savedOverlay').classList.add('show');
  syncBodyLock();
  loadSaved(false);
}
function closeSavedDrawer() {
  state.saved.open = false;
  clearTimeout(state.saved.scanTimer);
  $('savedOverlay').classList.remove('show');
  syncBodyLock();
}
function onSavedSearchInput() {
  state.saved.q = $('savedSearch').value || '';
  clearTimeout(state.saved.searchTimer);
  state.saved.searchTimer = setTimeout(() => loadSaved(false), 260);
}
function selectSavedFolder(folder) {
  state.saved.folder = folder || '';
  loadSaved(false);
}
async function loadSaved(showToast) {
  const seq = ++state.saved.loadSeq;
  state.saved.busy = true;
  try {
    const params = new URLSearchParams();
    if (state.saved.q) params.set('q', state.saved.q);
    if (state.saved.folder) params.set('folder', state.saved.folder);
    const qs = params.toString();
    const data = await apiGet('/api/saved' + (qs ? '?' + qs : ''), 25000);
    if (seq !== state.saved.loadSeq) return;
    state.saved.busy = false;
    renderSavedData(data);
    if (data && data.scanning) {
      clearTimeout(state.saved.scanTimer);
      state.saved.scanTimer = setTimeout(() => {
        if (!document.hidden && state.saved.open) loadSaved(false);
      }, 700);
      return;
    }
    if (showToast) toast('Đã quét lại nhạc đã lưu.');
  } catch (e) {
    if (seq !== state.saved.loadSeq) return;
    state.saved.busy = false;
    $('savedSummary').textContent = 'Không tải được danh sách';
    $('savedList').innerHTML = emptyStateHtml(SVG.warn, 'Không tải được nhạc đã lưu', e.message || String(e),
      '<button type="button" onclick="loadSaved(false)">Thử lại</button>');
    if (showToast) toast(e.message || 'Không tải được danh sách.', 4500);
  }
}
function renderSavedChips() {
  const folders = state.saved.folders || [];
  const box = $('savedFolderChips');
  let html = '<button type="button" class="chip' + (!state.saved.folder ? ' active' : '') + '" data-saved-folder="">Tất cả thư mục</button>';
  folders.forEach(f => {
    const label = f === '/' ? '/ (thư mục gốc)' : f;
    html += '<button type="button" class="chip' + (state.saved.folder === f ? ' active' : '') + '" data-saved-folder="' + esc(f) + '">' + esc(label) + '</button>';
  });
  box.innerHTML = html;
}
function renderSavedData(data) {
  state.saved.mounted = !!data.mounted;
  state.saved.items = Array.isArray(data.items) ? data.items : [];
  state.saved.folders = Array.isArray(data.folders) ? data.folders : [];
  state.saved.total = typeof data.total === 'number' ? data.total : state.saved.items.length;
  if (state.saved.folder && state.saved.folders.indexOf(state.saved.folder) < 0) state.saved.folder = '';
  if (state.saved.prevFolder !== undefined && state.saved.prevFolder && !state.saved.folder) loadSaved(false);
  state.saved.prevFolder = state.saved.folder;
  const scanning = !!data.scanning;
  const valid = data.valid !== false;
  $('savedSummary').textContent = state.saved.total + ' bài' + (state.saved.mounted ? '' : ' · Chưa gắn thẻ SD') +
    (state.saved.folder ? ' · ' + (state.saved.folder === '/' ? '/' : state.saved.folder) : '') +
    (scanning ? ' · Đang cập nhật…' : '');
  renderSavedChips();
  const list = $('savedList');
  if (!state.saved.mounted) {
    list.innerHTML = emptyStateHtml(SVG.sd, 'Chưa gắn thẻ SD',
      'Thẻ SD chưa được gắn hoặc đã được ngắt an toàn. Gắn lại thẻ để xem nhạc đã lưu.',
      '<button type="button" class="primary" data-saved-action="remount">Gắn lại SD</button>');
    return;
  }
  if (scanning && !valid) {
    list.innerHTML = emptyStateHtml(SVG.sd, 'Đang quét thẻ SD…',
      'Hệ thống đang đọc thư mục trên thẻ theo từng bước để giữ kết nối ổn định. Danh sách sẽ tự cập nhật.');
    return;
  }
  if (!state.saved.items.length) {
    if (state.saved.q || state.saved.folder) {
      list.innerHTML = emptyStateHtml(SVG.audio, 'Không có bài phù hợp',
        'Không tìm thấy bài nhạc nào khớp bộ lọc hiện tại trên thẻ SD.',
        '<button type="button" data-saved-action="clear-filter">Xóa bộ lọc</button>' +
        '<button type="button" class="primary" data-saved-action="remount">Gắn lại SD</button>');
    } else {
      list.innerHTML = emptyStateHtml(SVG.sd, 'Chưa có nhạc trên SD',
        'Thẻ SD đã gắn nhưng chưa có tệp nhạc nào được hỗ trợ (.mp3, .wav, .flac, .m4a, .ogg).',
        '<button type="button" class="primary" data-saved-action="remount">Gắn lại SD</button>' +
        '<button type="button" data-saved-action="open-manager">Quản lý SD</button>');
    }
    return;
  }
  list.innerHTML = state.saved.items.map((it, i) => {
    const playing = !!it.playing;
    return '<div class="saved-item' + (playing ? ' playing' : '') + '" data-saved-idx="' + i + '">' +
      '<button type="button" class="saved-main" data-saved-play="' + i + '" aria-label="Phát ' + esc(it.name) + '">' +
      '<span class="type-icon audio">' + SVG.audio + '</span>' +
      '<span class="mgr-text" style="display:grid;gap:3px">' +
      '<span class="mgr-name">' + esc(it.name) + '</span>' +
      '<span class="mgr-sub">' + esc(it.folder || '/') + ' · ' + fmtBytes(it.size) +
      (it.hasLrc ? ' <span class="tag lrc">.lrc</span>' : '') +
      (playing ? ' <span class="tag play">ĐANG PHÁT</span>' : '') + '</span></span></button>' +
      '<button type="button" class="icon-btn more-btn" data-saved-more="' + i + '" aria-label="Thao tác cho ' + esc(it.name) + '">' + SVG.more + '</button>' +
      '</div>';
  }).join('');
}
function playSavedItem(index) {
  const item = state.saved.items[index];
  if (!item) return;
  apiPost('/api/sd/play', { path: item.path }, 20000).then(() => {
    toast('Đang phát: ' + item.name);
    pollState();
    refreshSavedSummary(true);
    setTimeout(() => { if (state.saved.open) loadSaved(false); }, 300);
  }).catch(e => toast(e.message || 'Không phát được bài này.', 4500));
}
async function deleteSavedItem(index) {
  const item = state.saved.items[index];
  if (!item) return;
  const choice = await showDialog({
    title: 'Xóa nhạc đã lưu?',
    body: '<p>Xóa <b>' + esc(item.name) + '</b> khỏi thẻ SD?</p><p class="muted small">' + esc(item.path) + ' · ' + fmtBytes(item.size) + '</p>',
    checkbox: item.hasLrc ? { label: 'Xóa cả tệp lời .lrc đi kèm', checked: true } : null,
    actions: [
      { label: 'Hủy' },
      { label: 'Xóa', cls: 'danger', onClick: ctx => ({ deleteLrc: ctx.checkboxVisible ? ctx.check.checked : false }) }
    ]
  });
  if (!choice) return;
  try {
    await apiPost('/api/sd/delete', { paths: item.path, deleteLrc: choice.deleteLrc ? 1 : 0 }, 30000);
    toast('Đã xóa: ' + item.name);
    await afterSdMutation();
  } catch (e) { toast(e.message || 'Không xóa được tệp.', 5000); }
}
function openSavedItemActions(index) {
  const item = state.saved.items[index];
  if (!item) return;
  const lrcPath = item.path.replace(/\.[^./]+$/, '.lrc');
  openActionSheet(item.name, item.folder + ' · ' + fmtBytes(item.size), [
    { label: 'Phát ngay', icon: SVG.play, onClick: () => playSavedItem(index) },
    { label: 'Xem lời .lrc', icon: SVG.lrc, hidden: !item.hasLrc, onClick: () => previewFile(lrcPath) },
    { label: 'Mở thư mục trong Quản lý SD', icon: SVG.folder, onClick: () => { closeSavedDrawer(); openMgrFolder(item.folder || '/'); } },
    { label: 'Xóa khỏi SD', icon: SVG.trash, danger: true, onClick: () => deleteSavedItem(index) }
  ]);
}
function clearMgrSelection() {
  state.mgr.selected.clear();
  state.mgr.selectMode = false;
}
function updateMgrSelectBtn() {
  $('mgrSelectBtn').textContent = state.mgr.selectMode ? 'Xong' : 'Chọn';
}
function updateMgrFilterChips() {
  document.querySelectorAll('#mgrFilters .chip').forEach(ch => {
    ch.classList.toggle('active', ch.getAttribute('data-filter') === state.mgr.filter);
  });
}
function updateMgrSelectUI() {
  const barOn = state.mgr.selectMode || state.mgr.selected.size > 0;
  $('mgrSelBar').hidden = !barOn;
  $('fab').hidden = barOn;
  $('mgrSelCount').textContent = 'Đã chọn ' + state.mgr.selected.size;
  const none = state.mgr.selected.size === 0;
  $('mgrSelBar').querySelectorAll('[data-act="sel-move"],[data-act="sel-delete"]').forEach(b => { b.disabled = none; });
  $('mgrList').classList.toggle('select-mode', state.mgr.selectMode || state.mgr.selected.size > 0);
  $('mgrSelectBtn').textContent = state.mgr.selectMode ? 'Xong' : 'Chọn';
  applyMgrSelectionDom();
}
function applyMgrSelectionDom() {
  document.querySelectorAll('#mgrList .mgr-item').forEach(el => {
    const idx = Number(el.getAttribute('data-idx'));
    const e = state.mgr.entries[idx];
    if (!e) return;
    const sel = state.mgr.selected.has(e.path);
    el.classList.toggle('sel', sel);
    const chk = el.querySelector('.mgr-check');
    if (chk) { chk.classList.toggle('on', sel); chk.setAttribute('aria-checked', String(sel)); chk.innerHTML = sel ? SVG.check : ''; }
  });
}
function setMgrBusyInfo(text) { const el = $('mgrBusyInfo'); if (el) el.textContent = text || ''; }
function renderStorage(st) {
  if (!st) return;
  const pill = $('sdStatusPill');
  if (st.mounted && st.scanning && !st.valid) { pill.textContent = 'Đang quét…'; pill.className = 'pill warn'; }
  else if (st.mounted) { pill.textContent = st.scanning ? 'Đang cập nhật…' : 'Đã gắn'; pill.className = 'pill ok'; }
  else if (st.status === 'unmounted') { pill.textContent = 'Chưa gắn'; pill.className = 'pill warn'; }
  else { pill.textContent = 'Lỗi thẻ SD'; pill.className = 'pill bad'; }
  const pct = Math.max(0, Math.min(100, Number(st.usedPercent) || 0));
  $('sdMeterFill').style.width = pct + '%';
  if (st.mounted && st.scanning && !st.valid) {
    $('sdUsedText').textContent = 'Đang tính dung lượng…';
    $('sdFreeText').textContent = 'Danh sách tệp vẫn dùng bình thường';
  } else {
    $('sdUsedText').textContent = 'Đã dùng ' + fmtBytes(st.used) + ' / ' + fmtBytes(st.total) + ' (' + pct + '%)';
    $('sdFreeText').textContent = 'Còn trống ' + fmtBytes(st.free);
  }
  const stats = [];
  stats.push('<span class="pill blue">' + (st.folders || 0) + ' thư mục</span>');
  stats.push('<span class="pill ok">' + (st.audioFiles || 0) + ' bài nhạc</span>');
  stats.push('<span class="pill">' + (st.lrcFiles || 0) + ' lời .lrc</span>');
  if (st.tempFiles) stats.push('<span class="pill warn">' + st.tempFiles + ' tệp tạm</span>');
  if (st.truncated) stats.push('<span class="pill warn">Quét nhanh (giới hạn)</span>');
  $('sdStats').innerHTML = stats.join('');
  const busy = !!st.busy || state.uploads.active;
  $('sdUnmountBtn').disabled = !st.mounted || busy;
  $('sdRemountBtn').disabled = busy;
  $('sdBusyHint').hidden = !busy;
  if (busy) $('sdBusyHint').textContent = state.uploads.active ? 'Đang tải tệp lên SD…' : 'Đang có tác vụ tải xuống trên SD…';
}
async function refreshStorage() {
  try {
    const st = await apiGet('/api/sd/storage', 20000);
    renderStorage(st);
    const prevMounted = state.mgr.mounted;
    if (typeof st.mounted === 'boolean') { state.mgr.mounted = st.mounted; if (st.mounted) state.mgr.unmounted = false; }
    if (prevMounted === true && state.mgr.mounted === false) {
      state.mgr.unmounted = true;
      state.mgr.entries = []; state.mgr.total = 0; state.mgr.hasMore = false; state.mgr.error = '';
      renderMgrBreadcrumb(); renderMgrList();
    }
    if ((st.scanning || st.libraryScanning) && state.view === 'manager') {
      clearTimeout(state.storageRetryTimer);
      state.storageRetryTimer = setTimeout(() => {
        if (!document.hidden && state.view === 'manager' && !state.mgr.busy) refreshStorage();
      }, st.libraryScanning ? 700 : 1800);
    }
    return st;
  } catch (e) {
    const pill = $('sdStatusPill'); pill.textContent = 'Không đọc được'; pill.className = 'pill bad';
    return null;
  }
}
function renderMgrBreadcrumb() {
  const path = state.mgr.path || '/';
  const parts = path.split('/').filter(Boolean);
  $('mgrUpBtn').disabled = path === '/' || state.mgr.busy;
  let html = '<button type="button" class="crumb' + (parts.length === 0 ? ' current' : '') + '" data-crumb="/">Thẻ SD</button>';
  let acc = '';
  parts.forEach((p, i) => {
    acc += '/' + p;
    html += '<span class="crumb-sep" aria-hidden="true">/</span>' +
      '<button type="button" class="crumb' + (i === parts.length - 1 ? ' current' : '') + '" data-crumb="' + esc(acc) + '">' + esc(p) + '</button>';
  });
  $('mgrBreadcrumb').innerHTML = html;
  $('mgrBreadcrumb').scrollLeft = $('mgrBreadcrumb').scrollWidth;
}
function mgrEntryIconHtml(e) {
  let cls = 'other', icon = SVG.other;
  if (e.isDir) { cls = 'folder'; icon = SVG.folder; }
  else if (e.kind === 'audio') { cls = 'audio'; icon = SVG.audio; }
  else if (e.kind === 'lrc') { cls = 'lrc'; icon = SVG.lrc; }
  else if (e.kind === 'text') { cls = 'txt'; icon = SVG.text; }
  else if (e.temp) { cls = 'temp'; icon = SVG.temp; }
  return '<div class="type-icon ' + cls + '">' + icon + '</div>';
}
function renderMgrList() {
  const m = state.mgr;
  const list = $('mgrList');
  list.classList.toggle('grid', m.viewMode === 'grid');
  list.classList.toggle('select-mode', m.selectMode || m.selected.size > 0);
  $('mgrViewBtn').innerHTML = m.viewMode === 'grid' ? SVG.list : SVG.grid;
  $('mgrViewBtn').title = m.viewMode === 'grid' ? 'Chuyển kiểu danh sách' : 'Chuyển kiểu lưới';
  updateMgrFilterChips();
  updateMgrSelectUI();
  if (m.unmounted || (m.mounted === false)) {
    $('mgrPageInfo').textContent = 'Chưa gắn thẻ SD';
    list.innerHTML = emptyStateHtml(SVG.sd, 'Chưa gắn thẻ SD',
      'Gắn lại thẻ SD để duyệt và quản lý tệp.',
      '<button type="button" class="primary" data-mgr-action="remount">Gắn lại (Remount)</button>');
    return;
  }
  if (!m.entries.length) {
    $('mgrPageInfo').textContent = m.total ? ('0 / ' + m.total + ' mục') : '0 mục';
    if (m.error) {
      list.innerHTML = emptyStateHtml(SVG.warn, 'Không đọc được thư mục', m.error,
        '<button type="button" data-mgr-action="retry">Thử lại</button>' +
        '<button type="button" class="primary" data-mgr-action="remount">Gắn lại SD</button>');
    } else if (m.q || m.filter !== 'all') {
      list.innerHTML = emptyStateHtml(SVG.folder, 'Không có mục phù hợp', 'Không có tệp/thư mục nào khớp bộ lọc hoặc từ khóa hiện tại.',
        '<button type="button" data-mgr-action="clear-filter">Xóa bộ lọc & tìm kiếm</button>');
    } else {
      list.innerHTML = emptyStateHtml(SVG.folder, 'Thư mục trống', 'Thư mục này không có tệp hoặc thư mục con.',
        '<button type="button" class="primary" data-mgr-action="fab">Thêm tệp / thư mục</button>');
    }
    return;
  }
  const last = state.lastState;
  const playingPath = last && last.playing && !last.radio ? (last.trackPath || '') : '';
  let html = m.entries.map((e, i) => {
    const sel = m.selected.has(e.path);
    const playing = e.kind === 'audio' && playingPath && playingPath === e.path;
    let sub = '';
    if (e.isDir) sub = (e.count || 0) + ' mục';
    else sub = fmtBytes(e.size);
    if (e.kind === 'audio' && e.hasLrc) sub += ' <span class="tag lrc">.lrc</span>';
    if (e.temp) sub += ' <span class="tag temp">TẠM</span>';
    if (e.protected) sub += ' <span class="tag protected">BẢO VỆ</span>';
    if (playing) sub += ' <span class="tag play">ĐANG PHÁT</span>';
    return '<div class="mgr-item' + (sel ? ' sel' : '') + (playing ? ' playing' : '') + '" data-idx="' + i + '">' +
      '<span class="mgr-check' + (sel ? ' on' : '') + '" role="checkbox" aria-checked="' + (sel ? 'true' : 'false') + '">' + (sel ? SVG.check : '') + '</span>' +
      mgrEntryIconHtml(e) +
      '<div class="mgr-text"><div class="mgr-name">' + esc(e.name) + '</div><div class="mgr-sub">' + sub + '</div></div>' +
      '<button type="button" class="icon-btn more-btn" data-mgr-more="' + i + '" aria-label="Tùy chọn cho ' + esc(e.name) + '">' + SVG.more + '</button>' +
      '</div>';
  }).join('');
  if (m.hasMore) html += '<button type="button" class="btn load-more" id="mgrLoadMore" style="grid-column:1/-1">Tải thêm (' + m.entries.length + ' / ' + m.total + ')</button>';
  list.innerHTML = html;
  $('mgrPageInfo').textContent = m.total + ' mục' + (m.entries.length < m.total ? ' · Đang hiển thị ' + m.entries.length : '') +
    (m.q ? ' · Tìm "' + m.q + '"' : '');
}
async function loadMgrList(opts) {
  opts = opts || {};
  const append = !!opts.append;
  if (append && (state.mgr.loadingMore || !state.mgr.hasMore)) return;
  const seq = ++state.mgr.loadSeq;
  const offset = append ? state.mgr.entries.length : 0;
  if (!append) {
    state.mgr.error = '';
    if (!opts.keepSelection) clearMgrSelection();
  } else state.mgr.loadingMore = true;
  state.mgr.busy = true;
  setMgrBusyInfo('Đang tải danh sách…');
  renderMgrBreadcrumb();
  try {
    const params = new URLSearchParams();
    params.set('path', state.mgr.path || '/');
    params.set('filter', state.mgr.filter);
    params.set('sort', state.mgr.sort);
    params.set('order', state.mgr.order);
    if (state.mgr.q) params.set('q', state.mgr.q);
    params.set('offset', String(offset));
    params.set('limit', String(state.mgr.limit));
    const data = await apiGet('/api/sd/list?' + params.toString(), 30000);
    if (seq !== state.mgr.loadSeq) return;
    state.mgr.busy = false; state.mgr.loadingMore = false;
    state.mgr.unmounted = false; state.mgr.mounted = true; state.mgr.error = '';
    state.mgr.path = data.path || state.mgr.path;
    state.mgr.parent = data.parent || '/';
    const entries = Array.isArray(data.entries) ? data.entries : [];
    state.mgr.entries = append ? state.mgr.entries.concat(entries) : entries;
    state.mgr.total = Number(data.total) || 0;
    state.mgr.hasMore = !!data.hasMore;
    if (!append && !opts.keepSelection) { /* selection cleared above */ }
    setMgrBusyInfo('');
    renderMgrBreadcrumb();
    renderMgrList();
    updateMgrSelectUI();
  } catch (e) {
    if (seq !== state.mgr.loadSeq) return;
    state.mgr.busy = false; state.mgr.loadingMore = false;
    setMgrBusyInfo('');
    if (e.status === 503) {
      state.mgr.unmounted = true; state.mgr.mounted = false;
      state.mgr.entries = []; state.mgr.total = 0; state.mgr.hasMore = false; state.mgr.error = '';
      renderMgrBreadcrumb(); renderMgrList();
      refreshStorage();
    } else {
      if (!append) { state.mgr.entries = []; state.mgr.total = 0; state.mgr.hasMore = false; }
      state.mgr.error = e.message || 'Lỗi tải danh sách.';
      renderMgrBreadcrumb(); renderMgrList();
      toast(state.mgr.error, 5000);
    }
  }
}
async function refreshManager() {
  if (state.view !== 'manager') return;
  loadMgrList({ keepSelection: true });
  refreshStorage();
}
function openMgrFolder(path) {
  state.mgr.path = path || '/';
  state.mgr.filter = 'all';
  state.mgr.q = '';
  $('mgrSearch').value = '';
  updateMgrFilterChips();
  clearMgrSelection();
  updateMgrSelectBtn();
  if (state.view !== 'manager') switchView('manager');
  else { loadMgrList({ keepSelection: false }); refreshStorage(); }
}
function navigateMgr(path) { openMgrFolder(path); }
function mgrGoUp() {
  if (!state.mgr.path || state.mgr.path === '/') return;
  openMgrFolder(parentPath(state.mgr.path));
}
function onMgrSearchInput() {
  state.mgr.q = $('mgrSearch').value || '';
  clearTimeout(state.mgr.searchTimer);
  state.mgr.searchTimer = setTimeout(() => { loadMgrList({ keepSelection: false }); }, 300);
}
function onMgrSortChange() {
  const bits = ($('mgrSort').value || 'name|asc').split('|');
  state.mgr.sort = bits[0] || 'name';
  state.mgr.order = bits[1] || 'asc';
  loadMgrList({ keepSelection: false });
}
function setMgrFilter(filter) {
  state.mgr.filter = filter || 'all';
  updateMgrFilterChips();
  loadMgrList({ keepSelection: false });
}
function toggleMgrView() {
  state.mgr.viewMode = state.mgr.viewMode === 'grid' ? 'list' : 'grid';
  renderMgrList();
}
function toggleMgrSelectMode(force) {
  const on = force !== undefined ? force : !state.mgr.selectMode;
  state.mgr.selectMode = on;
  if (!on) state.mgr.selected.clear();
  updateMgrSelectBtn();
  renderMgrList();
  updateMgrSelectUI();
}
function toggleMgrSelectedIndex(idx) {
  const e = state.mgr.entries[idx];
  if (!e) return;
  if (state.mgr.selected.has(e.path)) state.mgr.selected.delete(e.path);
  else state.mgr.selected.add(e.path);
  updateMgrSelectUI();
}
async function selectAllMgrEntries() {
  state.mgr.selectMode = true;
  state.mgr.selected.clear();
  state.mgr.entries.forEach(e => { if (!e.protected) state.mgr.selected.add(e.path); });
  updateMgrSelectUI();
  renderMgrList();
  if (!state.mgr.hasMore) return;
  const snapPath = state.mgr.path;
  const snapFilter = state.mgr.filter;
  const snapQ = state.mgr.q;
  let offset = state.mgr.entries.length;
  let pages = 0;
  let more = state.mgr.hasMore;
  setMgrBusyInfo('Đang chọn tất cả…');
  try {
    while (more && pages < 40) {
      if (!state.mgr.selectMode || state.mgr.path !== snapPath || state.mgr.filter !== snapFilter || state.mgr.q !== snapQ) break;
      pages++;
      const params = new URLSearchParams();
      params.set('path', state.mgr.path || '/');
      params.set('filter', state.mgr.filter);
      params.set('sort', state.mgr.sort);
      params.set('order', state.mgr.order);
      if (state.mgr.q) params.set('q', state.mgr.q);
      params.set('offset', String(offset));
      params.set('limit', '50');
      const data = await apiGet('/api/sd/list?' + params.toString(), 30000);
      const entries = Array.isArray(data.entries) ? data.entries : [];
      entries.forEach(e => { if (!e.protected) state.mgr.selected.add(e.path); });
      offset += entries.length;
      more = !!data.hasMore && entries.length > 0;
    }
  } catch (e) { toast(e.message || 'Không chọn được tất cả.', 4500); }
  setMgrBusyInfo('');
  updateMgrSelectUI();
}
function handleMgrSelectionAction(act) {
  if (act === 'sel-all') { selectAllMgrEntries(); return; }
  if (act === 'sel-none') { clearMgrSelection(); updateMgrSelectBtn(); updateMgrSelectUI(); return; }
  const paths = Array.from(state.mgr.selected);
  if (!paths.length) { toast('Chưa chọn mục nào.'); return; }
  if (act === 'sel-move') {
    const excludePaths = paths.map(p => { const e = state.mgr.entries.find(x => x.path === p); return (e && e.isDir) ? e.path : null; }).filter(Boolean);
    moveOrCopyEntries(paths, false, excludePaths);
  } else if (act === 'sel-delete') {
    const entries = paths.map(p => {
      const loaded = state.mgr.entries.find(x => x.path === p);
      return loaded || { path: p, name: baseName(p), isDir: false, kind: extLower(p) === '.lrc' ? 'lrc' : (AUDIO_EXTS.indexOf(extLower(p)) >= 0 ? 'audio' : 'other'), protected: false };
    });
    deleteMgrEntries(entries, { batch: true });
  }
}
function infoRowHtml(k, v) { return '<div class="info-row"><span class="k">' + esc(k) + '</span><span class="v">' + esc(v) + '</span></div>'; }
function showFileInfo(entry) {
  if (!entry) return;
  let body = '<div class="info-grid">' +
    infoRowHtml('Tên', entry.name) +
    infoRowHtml('Đường dẫn', entry.path) +
    infoRowHtml('Loại', entry.isDir ? 'Thư mục' : ((entry.kind || 'other') + (entry.ext || extLower(entry.name)))) +
    infoRowHtml('Dung lượng', entry.isDir ? '—' : fmtBytes(entry.size)) +
    infoRowHtml('Sửa đổi', fmtDate(entry.mtime)) +
    infoRowHtml('Thuộc tính', (entry.temp ? 'Tệp tạm · ' : '') + (entry.protected ? 'Hệ thống / bảo vệ · ' : '') + (entry.hasLrc ? 'Có .lrc đi kèm' : 'Bình thường')) +
    '</div>';
  showDialog({ title: entry.isDir ? 'Thông tin thư mục' : 'Thông tin tệp', body: body, actions: [{ label: 'Đóng' }] });
}
async function previewFile(path) {
  try {
    const data = await apiGet('/api/sd/preview?path=' + encodeURIComponent(path), 20000);
    const html = '<div class="hint" style="margin-bottom:6px">' + esc(data.path || path) + ' · ' + fmtBytes(data.size) + '</div>' +
      '<pre class="preview-pre">' + esc(data.text || '') + '</pre>';
    showDialog({ title: data.name || baseName(path), body: html, actions: [{ label: 'Đóng' }] });
  } catch (e) { toast(e.message || 'Không xem trước được tệp.', 4500); }
}
function playMgrEntry(entry) {
  if (!entry) return;
  apiPost('/api/sd/play', { path: entry.path }, 20000).then(() => {
    toast('Đang phát: ' + entry.name);
    pollState();
    setTimeout(() => {
      pollState();
      if (state.view === 'manager') renderMgrList();
      if (state.saved.open) loadSaved(false);
      else refreshSavedSummary(true);
    }, 450);
  }).catch(e => toast(e.message || 'Không phát được tệp này.', 4500));
}
function downloadMgrEntry(entry) {
  if (!entry || entry.isDir) return;
  if (entry.protected) { toast('Không thể tải xuống tệp hệ thống.'); return; }
  const a = document.createElement('a');
  a.href = '/api/sd/download?path=' + encodeURIComponent(entry.path);
  a.download = entry.name;
  document.body.appendChild(a);
  a.click();
  a.remove();
  toast('Đang truyền tệp xuống điện thoại…', 3500);
  setTimeout(pollState, 900);
}
function handleMgrItemTap(idx) {
  const e = state.mgr.entries[idx];
  if (!e) return;
  if (e.isDir) navigateMgr(e.path);
  else if (e.kind === 'audio') playMgrEntry(e);
  else if (e.kind === 'lrc' || e.kind === 'text') previewFile(e.path);
  else showFileInfo(e);
}
async function renameMgrEntry(entry) {
  if (!entry || entry.protected) return;
  const isDir = !!entry.isDir;
  const ext = isDir ? '' : extLower(entry.name);
  let hasLrc = false;
  if (!isDir && entry.kind === 'audio') {
    try {
      const chk = await apiPost('/api/save/check', { folder: parentPath(entry.path), filename: entry.name, withLyric: 1 }, 15000);
      hasLrc = !!chk.lrcExists;
    } catch (_) { hasLrc = !!entry.hasLrc; }
  }
  const res = await showDialog({
    title: 'Đổi tên',
    body: '',
    input: { label: 'Tên mới', value: entry.name, placeholder: isDir ? 'Tên thư mục mới' : 'Tên tệp mới (giữ phần mở rộng)', maxlength: 100,
      hint: isDir ? 'Thư mục giữ nguyên vị trí hiện tại.' : (ext ? 'Phải giữ nguyên phần mở rộng ' + ext + '.' : '') },
    checkbox: hasLrc ? { label: 'Đổi tên cả tệp .lrc cùng tên', checked: true } : null,
    actions: [
      { label: 'Hủy' },
      { label: 'Đổi tên', cls: 'primary', onClick: async ctx => {
        const name = (ctx.input.value || '').trim();
        if (!name) { ctx.setError('Nhập tên mới.'); return false; }
        if (name === entry.name) { ctx.setError('Tên mới giống tên hiện tại.'); return false; }
        if (!isDir && ext && !name.toLowerCase().endsWith(ext)) { ctx.setError('Phải giữ nguyên phần mở rộng ' + ext + '.'); return false; }
        if (/[\x00-\x1f\x7f\\/:*?"<>|]/.test(name) || name.charAt(0) === '.' || name.endsWith('.') || name.endsWith(' ')) { ctx.setError('Tên chứa ký tự không hợp lệ trên FAT32.'); return false; }
        try {
          const out = await apiPost('/api/sd/rename', { path: entry.path, name: name, renameLrc: (ctx.checkboxVisible && ctx.check.checked) ? 1 : 0 }, 30000);
          return out;
        } catch (e) { ctx.setError(e.message || 'Không đổi tên được.'); return false; }
      } }
    ]
  });
  if (!res) return;
  toast('Đã đổi tên thành: ' + baseName(res.path || ''));
  await afterSdMutation();
}
async function fetchSdFolders(qs, timeoutMs) {
  const deadline = Date.now() + 20000;
  for (;;) {
    const data = await apiGet('/api/sd/folders' + (qs || ''), timeoutMs || 15000);
    if (!data || !data.scanning || Date.now() >= deadline) return data || { folders: [] };
    await new Promise(resolve => setTimeout(resolve, 450));
  }
}
async function moveOrCopyEntries(paths, isCopy, excludePaths) {
  if (!paths || !paths.length) return;
  if (!Array.isArray(excludePaths)) excludePaths = excludePaths ? [excludePaths] : [];
  let folders;
  try {
    const qs = excludePaths.length ? '?exclude=' + excludePaths.map(encodeURIComponent).join(';') : '';
    const data = await fetchSdFolders(qs, 20000);
    folders = Array.isArray(data.folders) ? data.folders : [];
  } catch (e) { toast(e.message || 'Không đọc được danh sách thư mục.', 4500); return; }
  const options = folders.map(f => ({
    value: f.path,
    label: (f.depth ? '— '.repeat(Math.min(f.depth, 5)) : '') + f.name + '  [' + f.path + ']'
  }));
  const res = await showDialog({
    title: isCopy ? 'Sao chép đến thư mục…' : 'Di chuyển đến thư mục…',
    body: '<p class="muted small">' + paths.length + ' mục được chọn. ' + (isCopy ? 'Dữ liệu được sao chép qua bộ đệm 4 KB và kiểm tra dung lượng trống.' : 'Di chuyển trực tiếp trên cùng thẻ SD.') + '</p>',
    select: { label: 'Thư mục đích', options: options, value: state.mgr.path || '/' },
    actions: [
      { label: 'Hủy' },
      { label: isCopy ? 'Sao chép' : 'Di chuyển', cls: 'primary', onClick: async ctx => {
        const dest = ctx.select ? ctx.select.value : '';
        if (!dest) { ctx.setError('Chọn thư mục đích.'); return false; }
        try {
          return await apiPost('/api/sd/' + (isCopy ? 'copy' : 'move'), { paths: paths.join('\n'), dest: dest }, 120000);
        } catch (e) { ctx.setError(e.message || 'Thao tác thất bại.'); return false; }
      } }
    ]
  });
  if (!res) return;
  toast((isCopy ? 'Đã sao chép ' : 'Đã di chuyển ') + paths.length + ' mục.');
  await afterSdMutation();
}
async function deleteMgrEntries(entries, opts) {
  opts = opts || {};
  if (!entries || !entries.length) return;
  const count = entries.length;
  const single = count === 1;
  const e0 = entries[0];
  const last = state.lastState;
  const currentPlaying = (last && last.playing && !last.radio) ? (last.trackPath || '') : '';
  const playingSelected = currentPlaying ? entries.filter(x => x.path === currentPlaying) : [];
  let body = '';
  if (single) {
    body = '<p>Xóa <b>' + esc(e0.name) + '</b> khỏi thẻ SD?</p><p class="muted small">' + esc(e0.path) +
      (e0.isDir ? ' · Toàn bộ tệp bên trong thư mục cũng bị xóa.' : '') + '</p>';
    if (playingSelected.length) {
      body += '<p class="hint">Đây là bài đang phát; thao tác xóa sẽ dừng phát bài này.</p>';
    }
  } else {
    body = '<p>Xóa <b>' + count + '</b> mục đã chọn khỏi thẻ SD?</p><ul>' +
      entries.slice(0, 6).map(e => '<li>' + esc(e.name) + '</li>').join('') +
      (count > 6 ? '<li>… và ' + (count - 6) + ' mục khác</li>' : '') + '</ul>';
    if (playingSelected.length) {
      body += '<p class="hint">Có bài đang phát trong danh sách; thao tác xóa sẽ dừng phát bài này.</p>';
    }
  }
  const anyAudio = entries.some(x => !x.isDir && x.kind === 'audio');
  const askLrc = opts.askLrc !== undefined ? opts.askLrc : anyAudio;
  const res = await showDialog({
    title: single ? 'Xóa mục?' : ('Xóa ' + count + ' mục đã chọn?'),
    body: body,
    checkbox: askLrc ? { label: 'Xóa kèm tệp lời .lrc cùng tên (nếu có)', checked: true } : null,
    actions: [
      { label: 'Hủy' },
      { label: 'Xóa', cls: 'danger', onClick: async ctx => {
        const deleteLrc = ctx.checkboxVisible && ctx.check.checked ? 1 : 0;
        try {
          const out = await apiPost('/api/sd/delete', { paths: entries.map(x => x.path).join('\n'), deleteLrc: deleteLrc }, 60000);
          return out;
        } catch (e) { ctx.setError(e.message || 'Không xóa được.'); return false; }
      } }
    ]
  });
  if (!res) return;
  const extraErr = res.errors && res.errors.length ? ' (' + res.errors.length + ' lỗi)' : '';
  toast('Đã xóa ' + (res.deleted !== undefined ? res.deleted : count) + ' mục' + extraErr + '.');
  await afterSdMutation();
}
function openMgrEntryActions(index) {
  const e = state.mgr.entries[index];
  if (!e) return;
  const actions = [];
  if (e.isDir) actions.push({ label: 'Mở thư mục', icon: SVG.folder, onClick: () => navigateMgr(e.path) });
  if (e.kind === 'audio' && !e.isDir && !e.protected) actions.push({ label: 'Phát ngay', icon: SVG.play, onClick: () => playMgrEntry(e) });
  if (e.kind === 'lrc' || e.kind === 'text') actions.push({ label: 'Xem trước', icon: SVG.lrc, onClick: () => previewFile(e.path) });
  if (!e.isDir && !e.protected) actions.push({ label: 'Tải xuống điện thoại', icon: SVG.download, onClick: () => downloadMgrEntry(e) });
  if (!e.protected) {
    actions.push({ label: 'Đổi tên', icon: SVG.edit, onClick: () => renameMgrEntry(e) });
    actions.push({ label: 'Di chuyển', icon: SVG.move, onClick: () => moveOrCopyEntries([e.path], false, e.isDir ? [e.path] : []) });
    actions.push({ label: 'Sao chép', icon: SVG.copy, onClick: () => moveOrCopyEntries([e.path], true, e.isDir ? [e.path] : []) });
  }
  actions.push({ label: 'Thông tin', icon: SVG.info, onClick: () => showFileInfo(e) });
  if (!e.protected) actions.push({ label: 'Xóa', icon: SVG.trash, danger: true, onClick: () => deleteMgrEntries([e], {}) });
  openActionSheet(e.name, e.path, actions);
}
async function afterSdMutation(opts) {
  opts = opts || {};
  if (!opts.keepSelection) { clearMgrSelection(); updateMgrSelectBtn(); }
  pollState();
  if (state.view === 'manager') {
    await Promise.all([refreshStorage(), loadMgrList({ keepSelection: !!opts.keepSelection })]);
  }
  if (state.saved.open) await loadSaved(false);
  else await refreshSavedSummary(true);
}
function openMgrFab() {
  openActionSheet('Thao tác trên thẻ SD', state.mgr.path || '/', [
    { label: 'Tạo thư mục mới', icon: SVG.plus, onClick: createMgrFolder },
    { label: 'Tải tệp lên từ điện thoại', icon: SVG.upload, onClick: triggerUploadPicker },
    { label: 'Dọn tệp tạm (.part/.tmp)', icon: SVG.clean, onClick: cleanMgrTemp },
    { label: 'Quét lại thư viện SD', icon: SVG.refresh, onClick: rescanMgrLibrary }
  ]);
}
async function createMgrFolder() {
  const res = await showDialog({
    title: 'Tạo thư mục mới',
    input: { label: 'Tên thư mục', value: '', placeholder: 'Tên thư mục mới', maxlength: 100, hint: 'Tạo trong: ' + (state.mgr.path || '/') },
    actions: [
      { label: 'Hủy' },
      { label: 'Tạo thư mục', cls: 'primary', onClick: async ctx => {
        const name = (ctx.input.value || '').trim();
        if (!name) { ctx.setError('Nhập tên thư mục.'); return false; }
        if (/[\\/:*?"<>|]/.test(name) || name.charAt(0) === '.' || name.endsWith('.') || name.endsWith(' ')) {
          ctx.setError('Tên thư mục chứa ký tự không hợp lệ trên FAT32.'); return false;
        }
        try { return await apiPost('/api/sd/mkdir', { parent: state.mgr.path || '/', name: name }, 20000); }
        catch (e) { ctx.setError(e.message || 'Không tạo được thư mục.'); return false; }
      } }
    ]
  });
  if (!res) return;
  toast('Đã tạo thư mục: ' + baseName(res.path || ''));
  await afterSdMutation();
}
async function cleanMgrTemp() {
  const go = await showDialog({
    title: 'Dọn tệp tạm?',
    body: '<p>Xóa tất cả tệp tạm <b>.part</b> / <b>.tmp</b> còn sót trên thẻ SD?</p><p class="hint">Không ảnh hưởng tệp nhạc hoặc lời đã lưu hoàn chỉnh.</p>',
    actions: [{ label: 'Hủy' }, { label: 'Dọn tệp tạm', cls: 'primary', onClick: async ctx => {
      try { return await apiPost('/api/sd/clean_temp', {}, 60000); }
      catch (e) { ctx.setError(e.message || 'Không dọn được tệp tạm.'); return false; }
    } }]
  });
  if (!go) return;
  if (go.pending) {
    toast(go.message || 'Đang quét thẻ SD, vui lòng thử lại sau ít giây.', 3200);
    await afterSdMutation();
    return;
  }
  const deleted = go.deleted !== undefined ? go.deleted : 0;
  toast(deleted ? ('Đã xóa ' + deleted + ' tệp tạm' + (go.freed ? ', giải phóng ' + fmtBytes(go.freed) : '') + '.') : 'Không có tệp tạm nào để xóa.');
  await afterSdMutation();
}
async function rescanMgrLibrary() {
  const refreshAfter = async () => {
    await pollState();
    if (state.view === 'manager') await loadMgrList({ keepSelection: true });
    if (state.saved.open) await loadSaved(false);
    else await refreshSavedSummary(true);
  };
  try {
    await apiPost('/api/sd/rescan', {}, 20000);
    toast('Đang quét lại thư viện SD…', 3200);
    if (state.view === 'manager') {
      const st = await refreshStorage();
      if (st && (st.libraryScanning || st.scanning)) {
        const deadline = Date.now() + 25000;
        const wait = async () => {
          if (document.hidden) return;
          if (Date.now() > deadline) { await refreshAfter(); return; }
          const cur = await refreshStorage();
          if (cur && (cur.libraryScanning || cur.scanning)) setTimeout(wait, 500);
          else await refreshAfter();
        };
        setTimeout(wait, 450);
        return;
      }
    }
    await refreshAfter();
  } catch (e) { toast(e.message || 'Không gửi được yêu cầu quét lại.', 4500); }
}
function triggerUploadPicker() {
  if (state.uploads.active) { toast('Đang tải tệp lên, hãy chờ hoặc hủy trước.'); return; }
  if (state.save.active) { toast('Đang có tác vụ lưu vào SD, hãy chờ hoặc hủy trước.'); return; }
  if (state.lastState && state.lastState.downloading) { toast('Đang có tác vụ tải xuống trên SD, thử lại sau.'); return; }
  if ((state.lastState && !state.lastState.sd) || state.mgr.mounted === false) { toast('Chưa gắn thẻ SD.'); return; }
  const inp = $('mgrUploadInput');
  inp.value = '';
  inp.click();
}
function updateUploadHeader(final) {
  const u = state.uploads;
  $('mgrUploadPanel').hidden = false;
  if (final) {
    $('mgrUploadTitle').textContent = u.aborted ? 'Đã hủy tải lên' : 'Kết quả tải lên SD';
    $('mgrUploadSummary').textContent = (u.aborted ? 'Đã hủy · ' : '') + u.saved + ' thành công' + (u.failed ? ' · ' + u.failed + ' lỗi' : '');
  } else {
    $('mgrUploadTitle').textContent = 'Đang tải tệp lên SD' + (u.total ? ' (' + Math.min(u.done + 1, u.total) + '/' + u.total + ')' : '');
    $('mgrUploadSummary').textContent = u.done + '/' + u.total + ' tệp';
  }
}
function renderUploadPanel(final) {
  updateUploadHeader(final);
  const u = state.uploads;
  $('mgrUploadItems').innerHTML = u.results.map((r, i) =>
    '<div class="upload-item ' + (r.status || 'waiting') + '" data-up-idx="' + i + '">' +
    '<div class="up-line"><span class="up-name">' + esc(r.name) + '</span><span class="up-msg">' + esc(r.msg || '') + '</span></div>' +
    '<div class="meter thin"><div style="width:' + (Number(r.pct) || 0) + '%"></div></div></div>').join('');
}
function updateUploadRow(index, patch, final) {
  const u = state.uploads;
  const r = u.results[index];
  if (!r) return;
  Object.assign(r, patch);
  const el = document.querySelector('#mgrUploadItems .upload-item[data-up-idx="' + index + '"]');
  if (!el) { renderUploadPanel(final); return; }
  el.className = 'upload-item ' + (r.status || 'waiting');
  const nm = el.querySelector('.up-name'); if (nm) nm.textContent = r.name || '';
  const msg = el.querySelector('.up-msg'); if (msg) msg.textContent = r.msg || '';
  const bar = el.querySelector('.meter > div'); if (bar) bar.style.width = (Number(r.pct) || 0) + '%';
  updateUploadHeader(!!final);
}
function startUploadFiles(files) {
  if (state.uploads.active) { toast('Đang có tệp khác được tải lên.'); return; }
  if (!files || !files.length) return;
  const folder = state.mgr.path || '/';
  const u = state.uploads;
  u.active = true; u.aborted = false; u.xhr = null; u.current = -1; u.folder = folder;
  u.queue = Array.from(files);
  u.total = u.queue.length; u.done = 0; u.saved = 0; u.failed = 0;
  u.results = u.queue.map(f => ({ name: f.name, status: 'waiting', pct: 0, msg: 'Chờ tải…', size: f.size }));
  $('mgrUploadCancelBtn').hidden = false;
  $('mgrUploadCancelBtn').disabled = false;
  $('mgrUploadCancelBtn').textContent = 'Hủy tải lên';
  $('mgrUploadCloseBtn').hidden = true;
  renderUploadPanel(false);
  runUploadQueue();
}
async function runUploadQueue() {
  const u = state.uploads;
  for (let i = 0; i < u.queue.length; i++) {
    if (u.aborted) { markRemainingUploadsAborted(i); break; }
    u.current = i;
    updateUploadHeader(false);
    await uploadOneFile(u.queue[i], i, u.folder);
    u.done++;
    u.current = -1;
  }
  finishUploads();
}
function markRemainingUploadsAborted(fromIndex) {
  const u = state.uploads;
  for (let i = fromIndex; i < u.results.length; i++) {
    const r = u.results[i];
    if (r.status === 'waiting') updateUploadRow(i, { status: 'error', msg: 'Đã hủy', pct: r.pct || 0 });
  }
}
function uploadOneFile(file, index, folder) {
  return new Promise(resolve => {
    const u = state.uploads;
    updateUploadRow(index, { name: file.name, status: 'uploading', msg: '0%', pct: 0, size: file.size });
    const xhr = new XMLHttpRequest();
    u.xhr = xhr;
    xhr.open('POST', '/api/sd/upload?folder=' + encodeURIComponent(folder), true);
    xhr.timeout = 120000;
    xhr.upload.onprogress = ev => {
      if (u.aborted) return;
      if (ev.lengthComputable && ev.total > 0) {
        const pct = Math.min(99, Math.floor(ev.loaded * 100 / ev.total));
        updateUploadRow(index, { status: 'uploading', msg: pct + '%', pct: pct });
      } else {
        updateUploadRow(index, { status: 'uploading', msg: 'Đang tải…', pct: 10 });
      }
    };
    const finish = (ok, aborted) => { if (u.xhr === xhr) u.xhr = null; resolve({ ok: ok, aborted: !!aborted }); };
    xhr.onload = () => {
      if (u.aborted) { finish(false, true); return; }
      if (xhr.status === 0) {
        u.failed++;
        updateUploadRow(index, { status: 'error', msg: 'Mất kết nối.', pct: u.results[index].pct || 0 });
        finish(false, false); return;
      }
      let data = null;
      try { data = JSON.parse(xhr.responseText || ''); } catch (_) { data = null; }
      const savedArr = data && Array.isArray(data.saved) ? data.saved : [];
      const errs = data && Array.isArray(data.errors) ? data.errors : [];
      if (savedArr.length > 0) {
        const info = savedArr[0] || {};
        const savedName = info.name || file.name;
        u.saved++;
        u.results[index].name = savedName;
        updateUploadRow(index, { name: savedName, status: 'done', msg: 'Đã lưu ' + fmtBytes(info.size || file.size), pct: 100 });
        finish(true, false); return;
      }
      const msg = (errs[0] && errs[0].error) || (data && (data.message || data.error)) || ('Tải lên thất bại (HTTP ' + xhr.status + ')');
      u.failed++;
      updateUploadRow(index, { status: 'error', msg: msg, pct: u.results[index].pct || 0 });
      finish(false, false);
    };
    xhr.onerror = () => {
      u.failed++;
      updateUploadRow(index, { status: 'error', msg: 'Mất kết nối khi tải lên.', pct: u.results[index].pct || 0 });
      finish(false, false);
    };
    xhr.onabort = () => {
      updateUploadRow(index, { status: 'error', msg: 'Đã hủy', pct: u.results[index].pct || 0 });
      finish(false, true);
    };
    xhr.ontimeout = () => {
      u.failed++;
      updateUploadRow(index, { status: 'error', msg: 'Hết thời gian tải lên.', pct: u.results[index].pct || 0 });
      finish(false, false);
    };
    const fd = new FormData();
    fd.append('file', file, file.name);
    try { xhr.send(fd); } catch (e) {
      u.failed++;
      updateUploadRow(index, { status: 'error', msg: e.message || 'Không gửi được tệp.', pct: u.results[index].pct || 0 });
      finish(false, false);
    }
  });
}
function cancelUploads() {
  const u = state.uploads;
  if (!u.active) return;
  u.aborted = true;
  $('mgrUploadCancelBtn').disabled = true;
  $('mgrUploadCancelBtn').textContent = 'Đang hủy…';
  markRemainingUploadsAborted(Math.max(0, u.current >= 0 ? u.current : 0));
  if (u.results[u.current]) updateUploadRow(u.current, { status: 'error', msg: 'Đã hủy', pct: u.results[u.current].pct || 0 });
  if (u.xhr) { try { u.xhr.abort(); } catch (_) {} }
  else if (u.current < 0) finishUploads();
}
function finishUploads() {
  const u = state.uploads;
  if (!u.active) return;
  u.active = false; u.xhr = null; u.current = -1;
  markRemainingUploadsAborted(0);
  $('mgrUploadCancelBtn').hidden = true;
  $('mgrUploadCloseBtn').hidden = false;
  renderUploadPanel(true);
  if (u.aborted) toast('Đã hủy tải tệp lên SD.', 3500);
  else if (u.failed) toast('Tải lên xong: ' + u.saved + ' thành công, ' + u.failed + ' lỗi.', 4500);
  else toast('Đã tải lên SD ' + u.saved + ' tệp.', 3500);
  setTimeout(async () => {
    await pollState();
    if (state.view === 'manager') await Promise.all([refreshStorage(), loadMgrList({ keepSelection: true })]);
    if (state.saved.open) await loadSaved(false);
    else await refreshSavedSummary(true);
    const s = await refreshStorage();
    if (s && s.busy) setTimeout(async () => { await refreshStorage(); if (state.view === 'manager') await loadMgrList({ keepSelection: true }); }, 1400);
  }, u.aborted ? 700 : 250);
}
function closeUploadPanel() {
  if (state.uploads.active) { toast('Hãy hủy hoặc chờ tải lên xong.'); return; }
  $('mgrUploadPanel').hidden = true;
  $('mgrUploadItems').innerHTML = '';
  state.uploads.results = [];
}
async function unmountSd() {
  const go = await showDialog({
    title: 'Ngắt thẻ SD an toàn?',
    body: '<p>Mọi thao tác đọc/ghi thẻ SD sẽ dừng. Nhạc đang phát từ thẻ SD cũng sẽ dừng.</p>',
    actions: [{ label: 'Hủy' }, { label: 'Ngắt an toàn', cls: 'danger', value: true }]
  });
  if (!go) return;
  try {
    const r = await apiPost('/api/sd/unmount', {}, 20000);
    toast(r.message || 'Đã ngắt thẻ SD an toàn.', 4000);
    state.mgr.unmounted = true; state.mgr.mounted = false;
    clearMgrSelection(); updateMgrSelectBtn();
    state.mgr.entries = []; state.mgr.total = 0; state.mgr.hasMore = false; state.mgr.error = '';
    await refreshStorage();
    renderMgrBreadcrumb(); renderMgrList(); updateMgrSelectUI();
    await pollState();
    if (state.saved.open) await loadSaved(false);
    else await refreshSavedSummary(true);
    if (state.save.open) { /* keep sheet; buttons re-evaluate on next action */ }
  } catch (e) { toast(e.message || 'Không ngắt được thẻ SD.', 5000); }
}
async function remountSd() {
  try {
    const r = await apiPost('/api/sd/remount', {}, 35000);
    toast(r.message || (r.mounted ? 'Đã gắn lại thẻ SD.' : 'Không gắn được thẻ SD.'), 4500);
    state.mgr.unmounted = false; state.mgr.mounted = !!r.mounted; state.mgr.error = '';
    if (r.mounted) {
      state.mgr.path = '/'; state.mgr.filter = 'all'; state.mgr.q = ''; state.mgr.parent = '/';
      $('mgrSearch').value = ''; updateMgrFilterChips();
      clearMgrSelection(); updateMgrSelectBtn();
    }
    await refreshStorage();
    await pollState();
    if (r.mounted) {
      if (state.view === 'manager') { await loadMgrList({ keepSelection: false }); }
    } else if (state.view === 'manager') {
      state.mgr.entries = []; state.mgr.total = 0;
      renderMgrBreadcrumb(); renderMgrList(); updateMgrSelectUI();
    }
    if (state.saved.open) await loadSaved(false);
    else await refreshSavedSummary(true);
  } catch (e) { toast(e.message || 'Không gắn lại được thẻ SD.', 5000); }
}
function sanitizeFatClient(v) {
  let s = String(v == null ? '' : v);
  s = s.replace(/[\x00-\x1f\x7f\\/:*?"<>|]/g, '');
  s = s.replace(/^[.\s]+/, '');
  return s;
}
function saveExtFromUrl(url) {
  let p = String(url || '');
  p = p.split('#')[0].split('?')[0];
  const e = extLower(p);
  return AUDIO_EXTS.indexOf(e) >= 0 ? e : '';
}
function urlBasename(url) {
  let p = String(url || '');
  p = p.split('#')[0].split('?')[0];
  const part = baseName(p);
  try { return decodeURIComponent(part); } catch (_) { return part; }
}
function stripAudioExt(name) {
  const lower = String(name || '').toLowerCase();
  for (const e of AUDIO_EXTS) if (lower.endsWith(e)) return String(name).slice(0, -e.length);
  return String(name || '');
}
function ensureSaveExt(name, ext) {
  let n = sanitizeFatClient(String(name || '').trim()).replace(/[ .]+$/, '');
  if (!n) return '';
  const lower = n.toLowerCase();
  if (AUDIO_EXTS.some(e => lower.endsWith(e))) return n;
  const x = (ext && AUDIO_EXTS.indexOf(String(ext).toLowerCase()) >= 0) ? String(ext).toLowerCase() : '.mp3';
  return n + x;
}
function saveWithLyric() {
  const wrap = $('saveLyricWrap');
  return !!(wrap && !wrap.hidden && $('saveLyric').checked);
}
function saveWithCover() {
  const wrap = $('saveCoverWrap');
  return !!(wrap && !wrap.hidden && $('saveCover').checked);
}
function setSaveConfirm(enabled, label) {
  const b = $('saveConfirmBtn');
  b.disabled = !enabled;
  b.textContent = label || 'Lưu SD';
}
function setSaveFormLocked(locked) {
  $('saveFilename').disabled = !!locked;
  $('saveFolder').disabled = !!locked;
  $('saveLyric').disabled = !!locked;
  $('saveCover').disabled = !!locked;
}
function resetSaveSheetUi() {
  const s = state.save;
  s.probeToken++; s.checkToken++;
  clearTimeout(s.probeTimer); clearTimeout(s.checkTimer);
  s.probe = null; s.check = null; s.supported = false; s.probeId = 0; s.locked = false;
  s.submitLock = false; s.cancelPending = false; s.filenameTouched = false;
  $('saveSubtitle').textContent = '';
  $('saveSourceCurrent').innerHTML = '';
  $('saveSourceRecent').innerHTML = '';
  $('saveFilename').value = '';
  $('saveFolder').innerHTML = '';
  $('saveLyricWrap').hidden = true;
  $('saveLyric').checked = false;
  $('saveCoverWrap').hidden = true;
  $('saveCover').checked = false;
  $('saveSheetStatus').hidden = true;
  $('saveSheetStatus').className = 'save-status';
  $('saveSheetStatusText').textContent = '';
  $('saveSheetStatusPct').textContent = '';
  $('saveSheetStatusFill').style.width = '0%';
  $('saveCancelBtn').hidden = true; $('saveCancelBtn').disabled = false;
  $('saveCloseBtn').textContent = 'Đóng';
  setSaveFormLocked(false);
  setSaveConfirm(false, 'Lưu SD');
  renderProbeBox('wait', 'Đang tải thông tin nguồn phát…', true);
  $('saveExtHint').textContent = 'Tên tệp sẽ được kiểm tra trùng trước khi lưu. Giữ phần mở rộng nhạc hợp lệ (.mp3, .wav, .flac, .m4a, .ogg).';
}
function renderProbeBox(kind, text, loading) {
  const box = $('saveProbeBox');
  box.className = 'probe-box ' + (kind || 'wait');
  let ico;
  if (loading) ico = '<span class="spinner" style="width:17px;height:17px"></span>';
  else if (kind === 'ok') ico = SVG.check;
  else if (kind === 'bad') ico = SVG.warn;
  else ico = SVG.info;
  box.innerHTML = '<span class="ico">' + ico + '</span><div>' + esc(text || '') + '</div>';
}
function populateSaveFolders(selected) {
  const s = state.save;
  const folders = s.folders && s.folders.length ? s.folders : [{ path: '/', name: 'Thẻ SD', depth: 0 }];
  $('saveFolder').innerHTML = folders.map(f => {
    const pad = f.depth ? '— '.repeat(Math.min(f.depth, 5)) : '';
    return '<option value="' + esc(f.path) + '">' + esc(pad + f.name + '  [' + f.path + ']') + '</option>';
  }).join('');
  if (selected && folders.some(f => f.path === selected)) $('saveFolder').value = selected;
  else $('saveFolder').value = '/';
}
function saveSourceGuiName(src) {
  if (!src) return 'Chưa có nguồn phát';
  if (src.local) return src.title || src.name || 'Đang phát từ SD';
  return src.title || src.name || 'Nguồn phát';
}
function renderSaveSource() {
  const s = state.save; const src = s.source;
  const box = $('saveSourceCurrent');
  if (!src) {
    box.innerHTML = '<div class="source-current"><div class="grow"><div class="source-name">Chưa có nguồn phát</div><div class="hint">Hãy phát một bài trên SD hoặc một luồng trực tuyến trước.</div></div></div>';
    return;
  }
  const sub = (src.artist ? src.artist + ' · ' : '') + (src.local ? (src.rawSuggested || 'Đang phát từ thẻ SD') : (src.url || ''));
  box.innerHTML = '<div class="source-current"><div class="type-icon audio" style="width:38px;height:38px">' +
    (src.local ? SVG.sd : SVG.link) + '</div><div class="grow"><div class="source-name">' + esc(saveSourceGuiName(src)) +
    '</div><div class="hint">' + esc(sub) + '</div></div><span class="pill ' + (src.local ? 'warn' : 'blue') + '">' +
    (src.local ? 'Đã có trên SD' : 'Trực tuyến') + '</span></div>';
}
function renderSaveRecent() {
  const s = state.save; const opts = s.opts;
  const box = $('saveSourceRecent');
  if (!opts) { box.innerHTML = ''; return; }
  const isLocal = !!(s.source && s.source.local);
  const choices = [];
  if (opts.url) {
    choices.push({ url: opts.url, name: opts.title || opts.suggestedName || 'Nguồn hiện tại', title: opts.title || 'Nguồn hiện tại',
      artist: opts.artist || '', current: true, rawSuggested: opts.suggestedName || '' });
  }
  (Array.isArray(opts.recent) ? opts.recent : []).forEach(r => {
    if (!r || !r.url || choices.some(c => c.url === r.url)) return;
    choices.push({ url: r.url, name: r.name || urlBasename(r.url) || 'Nguồn gần đây', title: r.name || urlBasename(r.url) || 'Nguồn gần đây',
      artist: '', current: false, rawSuggested: r.name || urlBasename(r.url) || 'audio' });
  });
  s.sourceChoices = choices;
  if (!choices.length || (choices.length <= 1 && !isLocal && s.source)) { box.innerHTML = ''; return; }
  const allowSwitch = isLocal;
  const disabled = ((s.locked || s.active) && !allowSwitch) ? ' disabled' : '';
  box.innerHTML = '<div class="recent-title">' + (isLocal ? 'Hoặc lưu nguồn trực tuyến gần đây' : 'Chọn nhanh nguồn gần đây') +
    '</div><div class="chips">' +
    choices.map((c, i) =>
      '<button type="button" class="chip' + (s.source && s.source.url === c.url ? ' active' : '') + '" data-save-src="' + i + '"' + disabled + '>' +
      esc(i === 0 && c.current ? 'Nguồn hiện tại' : c.name) + '</button>').join('') + '</div>';
}
function updateSaveLyricAvailability() {
  const s = state.save;
  const src = s.source;
  const has = !!(src && src.hasLyric && !src.local);
  $('saveLyricWrap').hidden = !has;
  $('saveLyric').checked = has;
  const hasCover = !!(src && src.hasCover && src.coverUrl && !src.local);
  $('saveCoverWrap').hidden = !hasCover;
  $('saveCover').checked = hasCover;
}
function applyDefaultSaveFilename() {
  const s = state.save;
  const src = s.source;
  if (!src) return;
  let raw = sanitizeFatClient(src.rawSuggested || src.name || 'audio');
  if (!raw) raw = 'audio';
  let base = sanitizeFatClient(stripAudioExt(raw));
  if (!base) base = raw;
  if (!base) base = 'audio';
  const ext = AUDIO_EXTS.indexOf((s.ext || '').toLowerCase()) >= 0 ? s.ext.toLowerCase() : '.mp3';
  const name = base + ext;
  $('saveFilename').value = name;
  s.filenameTouched = false;
  updateSaveExtHint();
}
function updateSaveExtHint() {
  const s = state.save;
  const ext = (s.ext && AUDIO_EXTS.indexOf(s.ext) >= 0) ? s.ext : '.mp3';
  let hint = 'Phần mở rộng đề xuất: ' + ext + '. Giữ phần mở rộng nhạc hợp lệ (.mp3, .wav, .flac, .m4a, .ogg).';
  if (s.probe && s.probe.supported) {
    if (s.probe.contentType) hint += ' Nguồn: ' + s.probe.contentType + '.';
    if (s.probe.contentLength > 0) hint += ' Dung lượng: ' + fmtBytes(s.probe.contentLength) + '.';
  }
  hint += ' Tệp được ghi tạm .part rồi đổi tên khi hoàn tất.';
  $('saveExtHint').textContent = hint;
}
function makeSourceFromChoice(choice) {
  const s = state.save; const opts = s.opts || {};
  const url = choice.url || '';
  const isCurrent = !!choice.current;
  const ext = saveExtFromUrl(url) || saveExtFromUrl(urlBasename(url)) || '.mp3';
  const suggested = choice.rawSuggested || urlBasename(url) || choice.name || 'audio';
  return {
    url: url, name: choice.name || '', title: choice.title || choice.name || '', artist: choice.artist || '',
    isCurrent: isCurrent, local: false,
    hasLyric: isCurrent && !!(opts.hasLyrics || opts.lyricUrl),
    lyricUrl: isCurrent ? (opts.lyricUrl || '') : '',
    hasCover: isCurrent && !!opts.coverUrl,
    coverUrl: isCurrent ? (opts.coverUrl || '') : '',
    rawSuggested: suggested, ext: ext
  };
}
function chooseSaveSource(index) {
  const s = state.save;
  if (s.active || s.submitLock) return;
  if (s.locked && !(s.source && s.source.local)) return;
  const choice = s.sourceChoices && s.sourceChoices[index];
  if (!choice) return;
  if (!s.foldersOk) {
    renderProbeBox('bad', 'Chưa gắn thẻ SD hoặc không đọc được thư mục đích.');
    setSaveConfirm(false, 'Lưu SD'); return;
  }
  s.locked = false;
  setSaveFormLocked(false);
  s.source = makeSourceFromChoice(choice);
  s.ext = s.source.ext;
  s.probe = null; s.check = null; s.supported = false; s.filenameTouched = false;
  renderSaveSource(); renderSaveRecent(); updateSaveLyricAvailability();
  applyDefaultSaveFilename(); updateSaveExtHint();
  runSaveProbe();
}
async function openSaveSheet(override) {
  const s = state.save;
  s.open = true;
  s.override = override || null;
  const mySeq = ++s.openSeq;
  $('saveOverlay').classList.add('show');
  syncBodyLock();
  if (s.active) {
    s.override = null;
    setSaveFormLocked(true);
    if (s.status) applySaveStatusToSheet(s.status);
    startSavePolling();
    return;
  }
  resetSaveSheetUi();
  clearTimeout(s.hideBarTimer);
  $('saveStatusBar').hidden = true;
  const sOpts = state.lastState;
  let optRes, foldRes, stRes;
  try {
    [optRes, foldRes, stRes] = await Promise.allSettled([
      apiGet('/api/save/options', 15000),
      fetchSdFolders('', 15000),
      apiGet('/api/save/status', 10000)
    ]);
  } catch (e) { optRes = { status: 'rejected', reason: e }; foldRes = { status: 'rejected', reason: e }; stRes = { status: 'rejected', reason: e }; }
  if (!s.open || s.openSeq !== mySeq) return;
  if (optRes.status !== 'fulfilled') {
    renderProbeBox('bad', 'Không đọc được thông tin nguồn phát: ' + (optRes.reason && optRes.reason.message || 'lỗi không rõ'));
    setSaveConfirm(false, 'Lưu SD');
    return;
  }
  let opts = optRes.value;
  if (s.override) {
    const ov = s.override;
    opts = Object.assign({}, opts, {
      url: ov.url || '', title: ov.title || '', artist: ov.artist || '',
      suggestedName: ov.suggestedName || '', hasLyrics: !!ov.hasLyric,
      lyricUrl: ov.lyricUrl || '', coverUrl: ov.coverUrl || '', local: false, alreadyOnSd: false,
      reason: '', message: '', radio: false, playing: false
    });
  }
  s.opts = opts;
  let folders = [];
  let foldersOk = false;
  if (foldRes.status === 'fulfilled' && Array.isArray(foldRes.value.folders)) {
    folders = foldRes.value.folders; foldersOk = true;
  }
  s.folders = folders; s.foldersOk = foldersOk;
  // If the page was reloaded while a save job is still running, adopt it instead of starting another.
  if (stRes.status === 'fulfilled' && stRes.value && (stRes.value.state === 'queued' || stRes.value.state === 'running')) {
    const st = stRes.value;
    s.active = true; s.locked = true; s.status = st; s.cancelPending = false;
    const stUrl = st.url || opts.url || '';
    const stName = st.name || st.finalName || 'audio';
    const stExt = saveExtFromUrl(stUrl) || (AUDIO_EXTS.indexOf(extLower(stName)) >= 0 ? extLower(stName) : '.mp3');
    s.ext = stExt;
    s.source = { url: stUrl, name: stName, title: stName, artist: opts.artist || '',
      isCurrent: !!stUrl && stUrl === opts.url, local: false, hasLyric: false, rawSuggested: stName, ext: stExt };
    populateSaveFolders((st.folder && foldersOk) ? st.folder : '/');
    $('saveFilename').value = stName;
    $('saveSubtitle').textContent = [opts.artist, stName].filter(Boolean).join(' · ') || '';
    renderSaveSource(); renderSaveRecent(); updateSaveLyricAvailability(); updateSaveExtHint();
    setSaveFormLocked(true);
    applySaveStatusToSheet(st);
    startSavePolling();
    return;
  }
  $('saveSubtitle').textContent = [opts.artist, opts.title].filter(Boolean).join(' · ') || '';
  if (opts.local || opts.alreadyOnSd) {
    const raw = opts.suggestedName || baseName(sOpts && sOpts.trackPath || '') || 'audio.mp3';
    const ext = extLower(raw) && AUDIO_EXTS.indexOf(extLower(raw)) >= 0 ? extLower(raw) : (saveExtFromUrl(opts.url) || '.mp3');
    s.ext = ext;
    s.source = { url: opts.url || '', name: raw, title: opts.title || stripAudioExt(raw), artist: opts.artist || '',
      isCurrent: true, local: true, alreadyOnSd: true, hasLyric: !!opts.hasLyrics, lyricUrl: '', hasCover: false, coverUrl: '', rawSuggested: raw, ext: ext };
    const trackFolder = parentPath((sOpts && sOpts.trackPath) || '/');
    populateSaveFolders(foldersOk ? trackFolder : '/');
    $('saveFilename').value = raw;
    s.filenameTouched = false;
    renderSaveSource(); renderSaveRecent(); updateSaveLyricAvailability();
    $('saveLyricWrap').hidden = true;
    s.locked = true; setSaveFormLocked(true);
    renderProbeBox('ok', 'Đã có trên SD');
    setSaveConfirm(false, 'Đã có trên SD');
    updateSaveExtHint();
    return;
  }
  const url = opts.url || '';
  if (!url) {
    s.source = null;
    populateSaveFolders('/');
    renderSaveSource(); renderSaveRecent(); updateSaveLyricAvailability();
    if (!foldersOk) renderProbeBox('bad', 'Chưa gắn thẻ SD hoặc không đọc được thư mục đích.');
    else if (s.sourceChoices && s.sourceChoices.length) renderProbeBox('wait', 'Chọn một nguồn gần đây để lưu vào SD.');
    else renderProbeBox('bad', opts.message || 'Chưa có nguồn phát để lưu.');
    setSaveConfirm(false, 'Lưu SD');
    return;
  }
  populateSaveFolders('/');
  const ext = saveExtFromUrl(url) || extLower(opts.suggestedName) || '.mp3';
  s.ext = AUDIO_EXTS.indexOf(ext.toLowerCase()) >= 0 ? ext.toLowerCase() : '.mp3';
  s.source = { url: url, name: opts.suggestedName || opts.title || 'audio', title: opts.title || opts.suggestedName || 'Nguồn hiện tại',
    artist: opts.artist || '', isCurrent: true, local: false, hasLyric: !!(opts.hasLyrics || opts.lyricUrl),
    lyricUrl: opts.lyricUrl || '', hasCover: !!opts.coverUrl, coverUrl: opts.coverUrl || '',
    rawSuggested: opts.suggestedName || urlBasename(url) || 'audio', ext: s.ext };
  renderSaveSource(); renderSaveRecent(); updateSaveLyricAvailability();
  applyDefaultSaveFilename(); updateSaveExtHint();
  setSaveFormLocked(false);
  if (opts.reason) {
    renderProbeBox('bad', opts.message || 'Nguồn không hỗ trợ lưu trực tiếp.');
    setSaveConfirm(false, 'Lưu SD');
    return;
  }
  if (!foldersOk) {
    renderProbeBox('bad', 'Chưa gắn thẻ SD hoặc không đọc được thư mục đích.');
    setSaveConfirm(false, 'Lưu SD');
    return;
  }
  await runSaveProbe();
}
function closeSaveSheet() {
  const s = state.save;
  s.open = false;
  s.override = null;
  $('saveOverlay').classList.remove('show');
  syncBodyLock();
  if (!s.active) {
    s.probeToken++; clearTimeout(s.probeTimer); clearTimeout(s.checkTimer);
  }
}
async function runSaveProbe() {
  const s = state.save;
  const token = ++s.probeToken;
  clearTimeout(s.probeTimer); clearTimeout(s.checkTimer);
  s.supported = false; s.probe = null; s.check = null; s.probeId = 0;
  const src = s.source;
  if (!src || !src.url) {
    renderProbeBox('bad', 'Chưa có nguồn phát để lưu.');
    setSaveConfirm(false, 'Lưu SD'); return;
  }
  renderProbeBox('wait', 'Đang kiểm tra nguồn và định dạng…', true);
  setSaveConfirm(false, 'Đang kiểm tra…');
  try {
    const res = await apiPost('/api/save/probe', { url: src.url }, 15000);
    if (token !== s.probeToken) return;
    if (res.pending && res.id) { s.probeId = res.id; pollSaveProbe(res.id, token, 0); return; }
    handleSaveProbeResult(res, token);
  } catch (e) {
    if (token !== s.probeToken) return;
    renderProbeBox('bad', e.message || 'Không kiểm tra được nguồn.');
    setSaveConfirm(false, 'Lưu SD');
  }
}
function pollSaveProbe(id, token, tries) {
  const s = state.save;
  if (token !== s.probeToken) return;
  if (tries === undefined) tries = 0;
  if (tries >= 150) {
    renderProbeBox('bad', 'Kiểm tra nguồn mất quá lâu (timeout).');
    setSaveConfirm(false, 'Lưu SD');
    return;
  }
  apiGet('/api/save/probe_result?id=' + encodeURIComponent(id), 15000).then(res => {
    if (token !== s.probeToken) return;
    if (res.pending) { s.probeTimer = setTimeout(() => pollSaveProbe(id, token, tries + 1), 700); return; }
    handleSaveProbeResult(res, token);
  }).catch(e => {
    if (token !== s.probeToken) return;
    renderProbeBox('bad', e.message || 'Không kiểm tra được nguồn.');
    setSaveConfirm(false, 'Lưu SD');
  });
}
function handleSaveProbeResult(res, token) {
  const s = state.save;
  if (token !== s.probeToken) return;
  s.probe = res; s.supported = !!res.supported;
  if (!res.supported) {
    renderProbeBox('bad', res.message || 'Nguồn không hỗ trợ lưu trực tiếp.');
    setSaveConfirm(false, 'Lưu SD');
    return;
  }
  const ext = (res.ext && AUDIO_EXTS.indexOf(String(res.ext).toLowerCase()) >= 0) ? String(res.ext).toLowerCase() : (s.ext || '.mp3');
  s.ext = ext;
  if (s.source) s.source.ext = ext;
  if (!s.filenameTouched) applyDefaultSaveFilename();
  updateSaveExtHint();
  runSaveCheck(token);
}
function scheduleSaveCheck() {
  const s = state.save;
  clearTimeout(s.checkTimer);
  s.checkTimer = setTimeout(() => {
    if (!s.active && !s.locked && s.supported && s.source && s.source.url) runSaveCheck();
  }, 320);
}
async function runSaveCheck(probeToken) {
  const s = state.save;
  if (!s.source || !s.supported) return;
  const token = ++s.checkToken;
  s.check = null;
  const filename = ($('saveFilename').value || '').trim();
  const folder = $('saveFolder').value || '/';
  if (!filename) {
    renderProbeBox('bad', 'Nhập tên tệp để lưu.');
    setSaveConfirm(false, 'Lưu SD'); return;
  }
  const lower = filename.toLowerCase();
  if (!AUDIO_EXTS.some(e => lower.endsWith(e))) {
    renderProbeBox('bad', 'Tên tệp cần phần mở rộng nhạc hợp lệ (.mp3, .wav, .flac, .m4a, .ogg).');
    setSaveConfirm(false, 'Lưu SD'); return;
  }
  if (!s.foldersOk) {
    renderProbeBox('bad', 'Chưa gắn thẻ SD hoặc không đọc được thư mục đích.');
    setSaveConfirm(false, 'Lưu SD'); return;
  }
  setSaveConfirm(false, 'Đang kiểm tra…');
  try {
    const data = await apiPost('/api/save/check', { filename: filename, folder: folder, withLyric: saveWithLyric() ? 1 : 0, withCover: saveWithCover() ? 1 : 0 }, 15000);
    if (token !== s.checkToken) return;
    if (probeToken !== undefined && probeToken !== s.probeToken) return;
    s.check = data;
    if (!data.ok || !data.mounted || !data.folderOk) {
      renderProbeBox('bad', data.message || (!data.mounted ? 'Chưa gắn thẻ SD.' : 'Thư mục đích không tồn tại.'));
      setSaveConfirm(false, 'Lưu SD'); return;
    }
    if (data.exists) {
      let msg = 'Đã có tệp trên SD' + (data.actual ? ': ' + data.actual : '') + '. Khi bấm Lưu SD, bạn có thể chọn Hủy, Đổi tên tự động';
      if (data.suggested) msg += ' (' + data.suggested + ')';
      msg += ' hoặc Ghi đè.';
      renderProbeBox('wait', msg);
      setSaveConfirm(true, 'Lưu SD'); return;
    }
    let msg = 'Sẵn sàng lưu vào ' + (folder === '/' ? '/' : folder + '/') + filename;
    if (s.probe && s.probe.supported) {
      if (s.probe.contentType) msg += ' · ' + s.probe.contentType;
      if (s.probe.contentLength > 0) msg += ' · ' + fmtBytes(s.probe.contentLength);
    }
    renderProbeBox('ok', msg);
    setSaveConfirm(true, 'Lưu SD');
  } catch (e) {
    if (token !== s.checkToken) return;
    renderProbeBox('bad', e.message || 'Không kiểm tra được tên tệp.');
    // The confirm button re-runs this check, so keep it usable after transient errors.
    setSaveConfirm(true, 'Lưu SD');
  }
}
function onSaveFilenameInput() {
  const s = state.save;
  if (s.locked || s.active) return;
  const el = $('saveFilename');
  const cleaned = sanitizeFatClient(el.value);
  if (cleaned !== el.value) el.value = cleaned;
  s.filenameTouched = true;
  updateSaveExtHint();
  scheduleSaveCheck();
}
function onSaveFilenameBlur() {
  const s = state.save;
  if (s.locked || s.active) return;
  const el = $('saveFilename');
  let v = sanitizeFatClient((el.value || '').trim());
  v = ensureSaveExt(v, s.ext);
  if (v && el.value !== v) el.value = v;
  s.filenameTouched = true;
  updateSaveExtHint();
  scheduleSaveCheck();
}
function onSaveFolderChange() {
  if (!state.save.active && !state.save.locked) scheduleSaveCheck();
}
function onSaveLyricChange() {
  if (!state.save.active && !state.save.locked) scheduleSaveCheck();
}
function applySaveStatusToSheet(st) {
  if (!st) return;
  const s = state.save;
  const name = st.state || 'idle';
  const box = $('saveSheetStatus');
  if (name === 'idle' || name === 'canceled') {
    box.hidden = true; box.className = 'save-status';
    return;
  }
  const pct = name === 'done' ? 100 : Math.max(0, Math.min(100, Number(st.percent) || 0));
  const hasTotal = Number(st.total) > 0;
  box.hidden = false;
  box.className = 'save-status' + (name === 'done' ? ' success' : (name === 'error' ? ' error' : ''));
  $('saveSheetStatusFill').style.width = pct + '%';
  $('saveSheetStatusPct').textContent = (name === 'queued' || name === 'running') ? ((name === 'running' && !hasTotal) ? fmtBytes(st.bytes || 0) : (pct + '%')) : (name === 'done' ? '100%' : '');
  const cancelBtn = $('saveCancelBtn');
  const closeBtn = $('saveCloseBtn');
  const pending = !!s.cancelPending;
  if (name === 'queued') {
    $('saveSheetStatusText').textContent = 'Đang chờ lưu ' + (st.name || st.finalName || '') + '…';
    cancelBtn.hidden = false; cancelBtn.disabled = pending; cancelBtn.textContent = pending ? 'Đang hủy…' : 'Hủy';
    closeBtn.textContent = 'Ẩn';
    setSaveFormLocked(true);
    setSaveConfirm(false, 'Đang lưu 0%');
  } else if (name === 'running') {
    const bytesInfo = st.total > 0 ? ' · ' + fmtBytes(st.bytes || 0) + ' / ' + fmtBytes(st.total) : ' · ' + fmtBytes(st.bytes || 0);
    $('saveSheetStatusText').textContent = 'Đang lưu ' + (st.name || st.finalName || '') + '…' + bytesInfo;
    cancelBtn.hidden = false; cancelBtn.disabled = pending; cancelBtn.textContent = pending ? 'Đang hủy…' : 'Hủy';
    closeBtn.textContent = 'Ẩn';
    setSaveFormLocked(true);
    setSaveConfirm(false, 'Đang lưu ' + (hasTotal ? (pct + '%') : fmtBytes(st.bytes || 0)));
  } else if (name === 'done') {
    $('saveSheetStatusText').textContent = 'Đã lưu vào SD' + (st.finalName ? ': ' + st.finalName : '') + (st.lyricSaved ? ' · kèm .lrc' : '') + (st.coverSaved ? ' · kèm ảnh bìa' : '');
    cancelBtn.hidden = true;
    closeBtn.textContent = 'Đóng';
    setSaveFormLocked(true);
    setSaveConfirm(false, 'Đã lưu');
  } else if (name === 'error') {
    $('saveSheetStatusText').textContent = 'Lỗi: ' + (st.message || 'Không lưu được vào SD.');
    cancelBtn.hidden = true;
    closeBtn.textContent = 'Đóng';
    setSaveFormLocked(true);
    setSaveConfirm(false, 'Lỗi');
  }
}
function applySaveStatusToBar(st) {
  const s = state.save;
  const bar = $('saveStatusBar');
  if (!st || !st.state || st.state === 'idle') { bar.hidden = true; return; }
  const name = st.state;
  if (name === 'canceled') {
    // Keep a brief notice for canceled jobs unless the sheet is showing retry.
    bar.hidden = false; bar.className = 'save-status';
    $('saveStatusText').textContent = 'Đã hủy lưu.';
    $('saveStatusFill').style.width = '0%';
    $('saveStatusCancel').hidden = true;
    scheduleSaveBarHide(6000, name);
    return;
  }
  bar.hidden = false;
  bar.className = 'save-status' + (name === 'done' ? ' success' : (name === 'error' ? ' error' : ''));
  const pct = name === 'done' ? 100 : Math.max(0, Math.min(100, Number(st.percent) || 0));
  $('saveStatusFill').style.width = pct + '%';
  if (name === 'queued') {
    $('saveStatusText').textContent = 'Đang chờ lưu vào SD: ' + (st.name || st.finalName || '') + '… 0%';
    $('saveStatusCancel').hidden = false; $('saveStatusCancel').disabled = !!s.cancelPending;
    $('saveStatusCancel').textContent = s.cancelPending ? 'Đang hủy…' : 'Hủy lưu';
  } else if (name === 'running') {
    const bytesInfo = st.total > 0 ? ' (' + fmtBytes(st.bytes || 0) + ' / ' + fmtBytes(st.total) + ')' : ' (' + fmtBytes(st.bytes || 0) + ')';
    const pctInfo = st.total > 0 ? (' ' + pct + '%') : '';
    $('saveStatusText').textContent = 'Đang lưu vào SD: ' + (st.name || st.finalName || '') + '…' + pctInfo + bytesInfo;
    $('saveStatusCancel').hidden = false; $('saveStatusCancel').disabled = !!s.cancelPending;
    $('saveStatusCancel').textContent = s.cancelPending ? 'Đang hủy…' : 'Hủy lưu';
  } else if (name === 'done') {
    $('saveStatusText').textContent = 'Đã lưu vào SD' + (st.finalName ? ': ' + st.finalName : '') + (st.lyricSaved ? ' · kèm .lrc' : '') + (st.coverSaved ? ' · kèm ảnh bìa' : '');
    $('saveStatusCancel').hidden = true;
    scheduleSaveBarHide(12000, name);
  } else if (name === 'error') {
    $('saveStatusText').textContent = 'Lỗi lưu SD: ' + (st.message || 'Không lưu được.');
    $('saveStatusCancel').hidden = true;
    scheduleSaveBarHide(15000, name);
  }
}
function scheduleSaveBarHide(ms, statusName) {
  const s = state.save;
  clearTimeout(s.hideBarTimer);
  s.hideBarTimer = setTimeout(() => {
    if (!s.active && s.status && s.status.state === statusName) $('saveStatusBar').hidden = true;
  }, ms);
}
async function cancelSaveJob() {
  const s = state.save;
  if (!s.active || s.cancelPending) return;
  s.cancelPending = true;
  $('saveCancelBtn').disabled = true; $('saveCancelBtn').textContent = 'Đang hủy…';
  $('saveStatusCancel').disabled = true; $('saveStatusCancel').textContent = 'Đang hủy…';
  try {
    await apiPost('/api/save/cancel', {}, 10000);
    toast('Đang hủy lưu…', 2000);
  } catch (e) {
    s.cancelPending = false;
    $('saveCancelBtn').disabled = false; $('saveCancelBtn').textContent = 'Hủy';
    $('saveStatusCancel').disabled = false; $('saveStatusCancel').textContent = 'Hủy lưu';
    toast(e.message || 'Không gửi được yêu cầu hủy.', 4500);
  }
}
function startSavePolling() {
  const s = state.save;
  if (s.polling) return;
  s.polling = true;
  (async () => {
    let failures = 0;
    while (s.active) {
      try {
        const st = await apiGet('/api/save/status', 10000);
        failures = 0;
        s.status = st;
        applySaveStatusToSheet(st);
        applySaveStatusToBar(st);
        if (st.state !== 'queued' && st.state !== 'running') {
          handleSaveFinished(st);
          break;
        }
      } catch (e) {
        failures++;
        if (failures >= 4) {
          const st = {
            state: 'error', message: e.message || 'Mất kết nối khi theo dõi tác vụ lưu.',
            name: (s.status && s.status.name) || '', finalName: '', percent: 0
          };
          s.status = st;
          applySaveStatusToSheet(st);
          applySaveStatusToBar(st);
          handleSaveFinished(st, true);
          break;
        }
      }
      await new Promise(r => setTimeout(r, 750));
    }
    s.polling = false;
  })();
}
function handleSaveFinished(st, localError) {
  const s = state.save;
  s.active = false;
  s.cancelPending = false;
  const stateName = st && st.state;
  if (stateName === 'done' && !localError) {
    s.locked = true;
    const msg = 'Đã lưu vào SD' + (st.finalName ? ': ' + st.finalName : '') + (st.lyricSaved ? ' · kèm .lrc' : '') + (st.coverSaved ? ' · kèm ảnh bìa' : '');
    toast(msg, 5000);
    scheduleSdRefreshAfterSave();
  } else if (stateName === 'error' || localError) {
    s.locked = true;
    toast('Lỗi lưu SD: ' + ((st && st.message) || 'Không lưu được.'), 6500);
  } else if (stateName === 'canceled') {
    s.locked = false;
    if (s.open) {
      setSaveFormLocked(false);
      renderSaveRecent();
      $('saveSheetStatus').hidden = true;
      $('saveSheetStatus').className = 'save-status';
      renderProbeBox('wait', 'Đã hủy lưu. Bạn có thể bấm Lưu SD để thử lại.');
      setSaveConfirm(true, 'Lưu SD');
      $('saveCancelBtn').hidden = true; $('saveCancelBtn').disabled = false; $('saveCancelBtn').textContent = 'Hủy';
      $('saveCloseBtn').textContent = 'Đóng';
      if (!s.supported && s.source && s.source.url && s.foldersOk) runSaveProbe();
    }
    toast('Đã hủy lưu.', 3000);
    scheduleSaveBarHide(5000, 'canceled');
  } else {
    s.locked = false;
    if (s.open) {
      setSaveFormLocked(false);
      renderSaveRecent();
      $('saveSheetStatus').hidden = true;
      setSaveConfirm(true, 'Lưu SD');
    }
  }
}
function scheduleSdRefreshAfterSave() {
  const refresh = async () => {
    await pollState();
    if (state.view === 'manager') { await refreshStorage(); await loadMgrList({ keepSelection: true }); }
    if (state.saved.open) await loadSaved(false);
    else await refreshSavedSummary(true);
  };
  setTimeout(refresh, 600);
  setTimeout(refresh, 1600);
}
async function confirmSaveStart() {
  const s = state.save;
  if (s.submitLock || s.active || s.locked) return;
  if (!s.source || !s.source.url) { toast('Không có nguồn phát để lưu.'); return; }
  if (!s.supported) {
    toast((s.probe && s.probe.message) || 'Nguồn chưa được kiểm tra hoặc không hỗ trợ lưu.');
    return;
  }
  let filename = ensureSaveExt(($('saveFilename').value || '').trim(), s.ext);
  if (!filename) { toast('Nhập tên tệp để lưu.'); return; }
  $('saveFilename').value = filename;
  const folder = $('saveFolder').value || '/';
  s.submitLock = true;
  setSaveConfirm(false, 'Đang kiểm tra…');
  try {
    let check;
    try {
      check = await apiPost('/api/save/check', { filename: filename, folder: folder, withLyric: saveWithLyric() ? 1 : 0, withCover: saveWithCover() ? 1 : 0 }, 15000);
    } catch (e) {
      renderProbeBox('bad', e.message || 'Không kiểm tra được tên tệp.');
      setSaveConfirm(true, 'Lưu SD'); return;
    }
    if (!check.ok || !check.mounted || !check.folderOk) {
      renderProbeBox('bad', check.message || (!check.mounted ? 'Chưa gắn thẻ SD.' : 'Thư mục đích không tồn tại.'));
      setSaveConfirm(false, 'Lưu SD'); return;
    }
    let dupe = '';
    if (check.exists) {
      let body = '<p>Đã có tệp trên thẻ SD' + (check.actual ? ': <b>' + esc(check.actual) + '</b>' : '') + '.</p>';
      if (check.lrcExists && !check.audioExists) body += '<p class="hint">Chỉ có tệp lời .lrc cùng tên.</p>';
      if (check.suggested) body += '<p class="hint">Tên tự động đề xuất: <b>' + esc(check.suggested) + '</b></p>';
      const renameLabel = 'Đổi tên tự động' + (check.suggested ? ' (' + check.suggested + ')' : ' (_1, _2…)');
      const choice = await showDialog({
        title: 'Tệp đã tồn tại trên SD',
        body: body,
        actions: [
          { label: 'Hủy', value: null },
          { label: renameLabel, value: 'rename', primary: true },
          { label: 'Ghi đè', value: 'overwrite', cls: 'danger' }
        ]
      });
      if (choice === null || choice === undefined || choice === false) {
        s.submitLock = false;
        setSaveConfirm(true, 'Lưu SD');
        let msg = 'Đã có tệp trên SD' + (check.actual ? ': ' + check.actual : '') + '. Khi bấm Lưu SD, bạn có thể chọn Hủy, Đổi tên tự động';
        if (check.suggested) msg += ' (' + check.suggested + ')';
        msg += ' hoặc Ghi đè.';
        renderProbeBox('wait', msg);
        return;
      }
      dupe = choice;
    }
    let res;
    try {
      res = await apiPost('/api/save/start', {
        url: s.source.url, folder: folder, filename: filename, dupe: dupe,
        withLyric: saveWithLyric() ? 1 : 0, lyricUrl: s.source.lyricUrl || '',
        withCover: saveWithCover() ? 1 : 0, coverUrl: s.source.coverUrl || ''
      }, 20000);
    } catch (e) {
      if (e.status === 409 && e.data && e.data.error === 'duplicate') {
        renderProbeBox('wait', 'Đã có tệp trên SD' + (e.data.actual ? ': ' + e.data.actual : '') +
          '. Bấm Lưu SD để chọn Hủy, Đổi tên tự động' + (e.data.suggested ? ' (' + e.data.suggested + ')' : '') + ' hoặc Ghi đè.');
        setSaveConfirm(true, 'Lưu SD');
        return;
      }
      renderProbeBox('bad', e.message || 'Không bắt đầu được lưu.');
      setSaveConfirm(false, 'Lưu SD');
      toast(e.message || 'Không bắt đầu được lưu.', 5500);
      return;
    }
    s.submitLock = false;
    s.active = true;
    s.cancelPending = false;
    s.locked = true;
    s.status = { state: 'queued', name: res.filename || filename, folder: res.folder || folder, percent: 0, bytes: 0, total: 0 };
    $('saveCancelBtn').disabled = false; $('saveCancelBtn').textContent = 'Hủy';
    $('saveStatusCancel').disabled = false; $('saveStatusCancel').textContent = 'Hủy lưu';
    setSaveFormLocked(true);
    renderSaveRecent();
    applySaveStatusToSheet(s.status);
    applySaveStatusToBar(s.status);
    startSavePolling();
  } catch (e) {
    setSaveConfirm(true, 'Lưu SD');
    toast(e.message || String(e), 4500);
  } finally {
    s.submitLock = false;
  }
}
function chooseScanWifi(index) {
  const box = $('scanResults');
  const list = box && box._scanList ? box._scanList : [];
  const net = list[index];
  if (!net) return;
  $('wifiSsid').value = net.ssid || '';
  $('wifiPassword').value = '';
  try { $('wifiPassword').focus(); } catch (_) {}
  toast('Đã điền Wi-Fi: ' + (net.ssid || '') + (net.open ? ' (mạng mở)' : ' — nhập mật khẩu nếu cần.'));
}
function cancelMgrLongPress() {
  clearTimeout(state.mgr.longPressTimer);
  state.mgr.longPressTimer = null;
  state.mgr.lpStart = null;
}
function handleMgrListClick(e) {
  if (state.mgr.longPressFired) { state.mgr.longPressFired = false; return; }
  const actBtn = e.target.closest('[data-mgr-action]');
  if (actBtn) {
    const a = actBtn.getAttribute('data-mgr-action');
    if (a === 'remount') remountSd();
    else if (a === 'retry') loadMgrList({ keepSelection: false });
    else if (a === 'clear-filter') {
      state.mgr.filter = 'all';
      state.mgr.q = '';
      $('mgrSearch').value = '';
      updateMgrFilterChips();
      loadMgrList({ keepSelection: false });
    } else if (a === 'fab') openMgrFab();
    return;
  }
  const more = e.target.closest('[data-mgr-more]');
  if (more) {
    e.stopPropagation();
    openMgrEntryActions(Number(more.getAttribute('data-mgr-more')));
    return;
  }
  if (e.target.closest('#mgrLoadMore')) {
    loadMgrList({ append: true, keepSelection: true });
    return;
  }
  const row = e.target.closest('.mgr-item');
  if (!row) return;
  const idx = Number(row.getAttribute('data-idx'));
  if (state.mgr.selectMode || state.mgr.selected.size > 0) {
    toggleMgrSelectedIndex(idx);
    return;
  }
  handleMgrItemTap(idx);
}
function handleMgrPointerDown(e) {
  if (e.pointerType === 'mouse' && e.button !== 0) return;
  const row = e.target.closest('.mgr-item');
  if (!row) return;
  if (e.target.closest('.more-btn')) return;
  const idx = Number(row.getAttribute('data-idx'));
  cancelMgrLongPress();
  state.mgr.lpStart = { x: e.clientX, y: e.clientY, idx: idx };
  state.mgr.longPressTimer = setTimeout(() => {
    const m = state.mgr;
    const start = m.lpStart;
    m.longPressTimer = null;
    m.lpStart = null;
    if (!start) return;
    const entry = m.entries[start.idx];
    if (!entry) return;
    m.longPressFired = true;
    setTimeout(() => { m.longPressFired = false; }, 800);
    if (navigator.vibrate) { try { navigator.vibrate(18); } catch (_) {} }
    m.selectMode = true;
    m.selected.add(entry.path);
    updateMgrSelectBtn();
    updateMgrSelectUI();
  }, 550);
}
function handleMgrPointerMove(e) {
  const start = state.mgr.lpStart;
  if (!start) return;
  if (Math.abs(e.clientX - start.x) > 10 || Math.abs(e.clientY - start.y) > 10) cancelMgrLongPress();
}
function handleSavedListClick(e) {
  const play = e.target.closest('[data-saved-play]');
  if (play) { playSavedItem(Number(play.getAttribute('data-saved-play'))); return; }
  const more = e.target.closest('[data-saved-more]');
  if (more) { e.stopPropagation(); openSavedItemActions(Number(more.getAttribute('data-saved-more'))); return; }
  const act = e.target.closest('[data-saved-action]');
  if (!act) return;
  const a = act.getAttribute('data-saved-action');
  if (a === 'remount') remountSd();
  else if (a === 'clear-filter') {
    state.saved.q = '';
    state.saved.folder = '';
    $('savedSearch').value = '';
    loadSaved(false);
  } else if (a === 'open-manager') {
    closeSavedDrawer();
    switchView('manager');
  }
}
function bindEvents() {
  $('tracks').addEventListener('click', e => {
    const b = e.target.closest('[data-track-play]');
    if (!b) return;
    playTrackAt(Number(b.getAttribute('data-track-play')));
  });
  $('saved').addEventListener('click', async e => {
    const con = e.target.closest('[data-wifi-connect]');
    if (con) {
      const i = Number(con.getAttribute('data-wifi-connect'));
      try {
        await cmd('saved_wifi', { index: i });
        toast('Đang kết nối Wi-Fi đã lưu… Thiết bị có thể khởi động lại.', 4000);
      } catch (_) {}
      return;
    }
    const del = e.target.closest('[data-wifi-del]');
    if (del) {
      const i = Number(del.getAttribute('data-wifi-del'));
      const arr = (state.lastState && Array.isArray(state.lastState.saved)) ? state.lastState.saved : [];
      const w = arr[i];
      const ok = await showDialog({
        title: 'Xóa mạng Wi-Fi đã lưu?',
        body: '<p>Xóa <b>' + esc(w ? w.ssid : 'mạng này') + '</b> khỏi danh sách mạng đã lưu?</p>',
        actions: [{ label: 'Hủy' }, { label: 'Xóa', cls: 'danger', value: true }]
      });
      if (!ok) return;
      try { await cmd('saved_wifi_delete', { index: i }); toast('Đã xóa mạng Wi-Fi đã lưu.'); } catch (_) {}
    }
  });
  $('scanResults').addEventListener('click', e => {
    const b = e.target.closest('[data-scan-index]');
    if (!b || b.disabled) return;
    chooseScanWifi(Number(b.getAttribute('data-scan-index')));
  });

  // Saved music drawer
  $('savedList').addEventListener('click', handleSavedListClick);
  $('savedFolderChips').addEventListener('click', e => {
    const ch = e.target.closest('[data-saved-folder]');
    if (!ch) return;
    selectSavedFolder(ch.getAttribute('data-saved-folder') || '');
  });

  // SD manager toolbar and list
  $('mgrFilters').addEventListener('click', e => {
    const ch = e.target.closest('[data-filter]');
    if (!ch) return;
    setMgrFilter(ch.getAttribute('data-filter'));
  });
  $('mgrBreadcrumb').addEventListener('click', e => {
    const c = e.target.closest('[data-crumb]');
    if (!c) return;
    navigateMgr(c.getAttribute('data-crumb') || '/');
  });
  const mgrList = $('mgrList');
  mgrList.addEventListener('click', handleMgrListClick);
  mgrList.addEventListener('pointerdown', handleMgrPointerDown);
  mgrList.addEventListener('pointermove', handleMgrPointerMove);
  mgrList.addEventListener('pointerup', cancelMgrLongPress);
  mgrList.addEventListener('pointercancel', cancelMgrLongPress);
  mgrList.addEventListener('pointerleave', cancelMgrLongPress);
  mgrList.addEventListener('contextmenu', e => {
    if (e.target.closest('.mgr-item')) e.preventDefault();
  });
  $('mgrSelBar').addEventListener('click', e => {
    const b = e.target.closest('[data-act]');
    if (!b || b.disabled) return;
    handleMgrSelectionAction(b.getAttribute('data-act'));
  });
  $('mgrUploadInput').addEventListener('change', e => {
    const files = e.target.files ? Array.from(e.target.files) : [];
    e.target.value = '';
    if (files.length) startUploadFiles(files);
  });

  // Save sheet controls
  $('saveSourceRecent').addEventListener('click', e => {
    const b = e.target.closest('[data-save-src]');
    if (!b || b.disabled) return;
    chooseSaveSource(Number(b.getAttribute('data-save-src')));
  });
  $('saveLyric').addEventListener('change', onSaveLyricChange);
  $('saveFilename').addEventListener('blur', onSaveFilenameBlur);

  // Keyboard accessibility
  document.addEventListener('keydown', e => {
    if (e.key !== 'Escape' && e.key !== 'Esc') return;
    if ($('dialogOverlay').classList.contains('show')) { cancelDialog(); return; }
    if ($('actionOverlay').classList.contains('show')) { closeActionSheet(); return; }
    if ($('savedOverlay').classList.contains('show')) { closeSavedDrawer(); return; }
    if ($('saveOverlay').classList.contains('show')) { closeSaveSheet(); return; }
  });
  const tabs = document.querySelector('.tabs');
  if (tabs) tabs.addEventListener('keydown', e => {
    if (e.key !== 'ArrowLeft' && e.key !== 'ArrowRight') return;
    e.preventDefault();
    switchView(state.view === 'control' ? 'manager' : 'control');
    const target = state.view === 'control' ? $('tabControl') : $('tabManager');
    if (target) target.focus();
  });

  document.addEventListener('visibilitychange', () => {
    if (document.visibilityState !== 'visible') return;
    pollState();
    if (state.view === 'manager') refreshStorage();
  });
}
async function syncManagerOnLibraryChange() {
  if (document.hidden || state.view !== 'manager') return;
  const s = state.lastState;
  if (!s) return;
  const ver = s.libraryVersion;
  if (state.mgrSeenVer === undefined) { state.mgrSeenVer = ver; return; }
  if (ver === state.mgrSeenVer) return;
  state.mgrSeenVer = ver;
  if (state.mgr.busy || state.mgr.loadingMore || state.uploads.active || state.save.active) return;
  loadMgrList({ keepSelection: true });
  refreshStorage();
}
function initApp() {
  bindEvents();
  ytmInit();
  $('mgrViewBtn').innerHTML = SVG.grid;
  pollState();
  setInterval(() => { if (!document.hidden) pollState(); }, 1500);
  setInterval(syncManagerOnLibraryChange, 1300);
}
if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', initApp);
else initApp();
'use strict';
function ytmNormalizeServer(raw) {
  let v = String(raw || '').trim().replace(/\s+/g, '');
  if (!v) return '';
  while (v.endsWith('/')) v = v.slice(0, -1);
  if (!v) return '';
  const isIpv4 = h => /^(25[0-5]|2[0-4]\d|1\d\d|[1-9]?\d)(\.(25[0-5]|2[0-4]\d|1\d\d|[1-9]?\d)){3}$/.test(h);
  const localHostName = h => isIpv4(h) || h === 'localhost' || h.endsWith('.local') || h.indexOf('.') < 0;
  let scheme = '';
  if (!/^https?:\/\//i.test(v)) {
    const host = v.split('/')[0].split(':')[0].toLowerCase();
    if (!host) return '';
    scheme = localHostName(host) ? 'http' : 'https';
    v = scheme + '://' + v;
  } else {
    const pe = v.indexOf('://');
    scheme = v.slice(0, pe).toLowerCase();
    v = scheme + '://' + v.slice(pe + 3);
  }
  const m = v.match(/^https?:\/\/([^/]+)(.*)$/i);
  if (!m) return '';
  const authority = m[1], tail = m[2] || '';
  let host = authority, port = '';
  const colon = authority.lastIndexOf(':');
  if (colon >= 0) {
    port = authority.slice(colon + 1);
    if (!/^\d+$/.test(port)) return '';
    const n = Number(port);
    if (n < 1 || n > 65535) return '';
    host = authority.slice(0, colon);
  }
  if (!host) return '';
  const hl = host.toLowerCase();
  if (scheme === 'http' && hl.endsWith('trycloudflare.com')) scheme = 'https';
  if (!port && scheme === 'http' && localHostName(hl)) port = '8765';
  v = scheme + '://' + host + (port ? ':' + port : '') + tail;
  while (v.endsWith('/') && v.length > scheme.length + 3) v = v.slice(0, -1);
  return v.length >= 9 && v.length <= 180 ? v : '';
}
function ytmBase() {
  const inp = $('ytmServer');
  let raw = inp && inp.value ? inp.value : '';
  if (!raw && state.lastState) raw = state.lastState.ytmServer || state.lastState.ytmActive || state.lastState.ytmPublic || '';
  return ytmNormalizeServer(raw);
}
function ytmAbs(path) {
  if (!path) return '';
  if (/^https?:\/\//i.test(path)) return path;
  return ytmBase() + (path.charAt(0) === '/' ? path : '/' + path);
}
function ytmFmtDuration(sec) {
  const total = Math.max(0, Math.floor(Number(sec) || 0));
  return Math.floor(total / 60) + ':' + String(total % 60).padStart(2, '0');
}
function ytmTruncateUtf8(s, maxBytes) {
  let out = '', bytes = 0;
  for (const ch of String(s || '')) {
    const cp = ch.codePointAt(0);
    const n = cp < 0x80 ? 1 : cp < 0x800 ? 2 : cp < 0x10000 ? 3 : 4;
    if (bytes + n > maxBytes) break;
    out += ch; bytes += n;
  }
  return out;
}
function ytmSetActiveTab(tab) {
  document.querySelectorAll('#ytmTabs .chip').forEach(c => {
    c.classList.toggle('active', !!tab && c.getAttribute('data-ytm-tab') === tab);
  });
}
function ytmSetStatus(kind, text) {
  const box = $('ytmResults');
  if (!box) return;
  if (kind === 'loading') {
    box.innerHTML = '<div class="ytm-loading muted small"><span class="spinner"></span>' + esc(text || 'Đang tải…') + '</div>';
  } else {
    box.innerHTML = '<div class="ytm-empty muted small' + (kind === 'error' ? ' ytm-error' : '') + '">' + esc(text || '') + '</div>';
  }
}
async function ytmApi(path, opts) {
  const base = ytmBase();
  if (!base) throw new Error('Chưa cấu hình máy chủ YTMusicServer.');
  let proxyPath = path;
  if (path.indexOf('/api/feed') === 0) proxyPath = '/api/ytm/feed' + path.slice('/api/feed'.length);
  else if (path.indexOf('/api/search') === 0) proxyPath = '/api/ytm/search' + path.slice('/api/search'.length);
  else if (path.indexOf('/api/status') === 0) proxyPath = '/api/ytm/status' + path.slice('/api/status'.length);
  const sep = proxyPath.indexOf('?') >= 0 ? '&' : '?';
  const reqUrl = proxyPath + sep + 'server=' + encodeURIComponent(base);
  const timeoutMs = (opts && opts.timeoutMs) || 24000;
  const ctrl = new AbortController();
  const timer = setTimeout(() => ctrl.abort(), timeoutMs);
  let res, text;
  try {
    res = await fetch(reqUrl, { signal: ctrl.signal, cache: 'no-store', headers: { 'Accept': 'application/json' } });
    text = await res.text();
  } catch (e) {
    if (e && e.name === 'AbortError') throw new Error('YTMusicServer phản hồi quá lâu. Thử lại.');
    throw new Error('Không kết nối được ESP32 / YTMusicServer (' + base + '). Kiểm tra kết nối Wi‑Fi.');
  } finally { clearTimeout(timer); }
  let data = null;
  try { data = text ? JSON.parse(text) : null; } catch (_) {}
  if (!res.ok) {
    const msg = data && (data.message || data.error) ? (data.message || data.error) : ('HTTP ' + res.status);
    throw new Error('YTMusicServer lỗi: ' + msg);
  }
  if (data === null) throw new Error('Phản hồi không hợp lệ từ YTMusicServer.');
  return data;
}
function ytmRender() {
  const box = $('ytmResults');
  if (!box) return;
  const items = state.ytm.items || [];
  if (!items.length && !state.ytm.hasMore) {
    ytmSetStatus('empty', 'Không tìm thấy bài nào. Thử từ khóa khác.');
    return;
  }
  let html = items.map((t, i) => {
    const cover = ytmAbs('/cover/' + encodeURIComponent(t.id) + '.jpg?size=130');
    const subParts = [];
    if (t.artist) subParts.push(t.artist);
    if (t.album) subParts.push(t.album);
    if (t.dur) subParts.push(ytmFmtDuration(t.dur));
    const active = state.ytm.activeId && t.id === state.ytm.activeId ? ' active' : '';
    return '<div class="ytm-item' + active + '" data-ytm-index="' + i + '">' +
      '<img class="ytm-cover" loading="lazy" alt="" src="' + esc(cover) + '" onerror="this.style.visibility=\'hidden\'">' +
      '<div class="ytm-info"><div class="ytm-title">' + esc(t.title || t.id) + '</div>' +
      '<div class="ytm-sub">' + esc(subParts.join(' · ') || 'YouTube Music') + '</div></div>' +
      '<div class="ytm-actions">' +
      '<button type="button" class="small-btn primary" data-ytm-play="' + i + '">▶ Phát</button>' +
      '<button type="button" class="small-btn" data-ytm-save="' + i + '">⬇ Lưu SD</button>' +
      '</div></div>';
  }).join('');
  let pager = '';
  if (state.ytm.hasMore) {
    pager = '<div class="ytm-pager"><button type="button" class="small-btn primary" data-ytm-next="1"' + (state.ytm.loadingMore ? ' disabled' : '') + '>' + (state.ytm.loadingMore ? 'Đang tải…' : 'Trang tiếp theo →') + '</button></div>';
  } else if (items.length) {
    pager = '<div class="ytm-pager muted small">Đã hết danh sách.</div>';
  }
  box.innerHTML = html + pager;
}
async function ytmRun(kind, arg, page, append) {
  const seq = ++state.ytm.seq;
  const pg = Math.max(0, Number(page) || 0);
  if (!ytmBase()) {
    state.ytm.loading = false; state.ytm.loadingMore = false;
    state.ytm.items = []; state.ytm.hasMore = false;
    ytmSetStatus('error', 'Chưa cấu hình máy chủ YTMusicServer. Nhập IP hoặc link Cloudflare ở mục “Kết nối máy chủ (IP / Cloudflare)” bên dưới.');
    return false;
  }
  if (append) {
    state.ytm.loadingMore = true;
    ytmRender();
  } else {
    state.ytm.loading = true;
    state.ytm.loadingMore = false;
    ytmSetStatus('loading', kind === 'search' ? 'Đang tìm trên YouTube Music…' : 'Đang tải gợi ý…');
  }
  try {
    let path;
    if (kind === 'search') {
      path = '/api/search?q=' + encodeURIComponent(arg || '') + '&tab=' + encodeURIComponent(state.ytm.tab || '') +
        '&limit=20&page=' + pg + '&meta=1';
    } else {
      path = '/api/feed?tab=' + encodeURIComponent(arg || state.ytm.tab || 'trending') +
        '&limit=20&page=' + pg + '&meta=1';
    }
    const data = await ytmApi(path);
    if (seq !== state.ytm.seq) return false;
    const raw = Array.isArray(data) ? data : ((data && Array.isArray(data.items)) ? data.items : []);
    const got = raw.filter(t => t && t.id);
    state.ytm.kind = kind;
    state.ytm.arg = arg || state.ytm.tab || 'trending';
    state.ytm.page = (data && typeof data.page === 'number') ? data.page : pg;
    state.ytm.hasMore = !!(data && typeof data.hasMore === 'boolean' ? data.hasMore : (got.length >= 20 && pg < 50));
    state.ytm.loaded = true;
    if (append) {
      const seen = new Set(state.ytm.items.map(t => t.id));
      for (const t of got) if (!seen.has(t.id)) { state.ytm.items.push(t); seen.add(t.id); }
    } else {
      state.ytm.items = got;
    }
    ytmRender();
    return true;
  } catch (e) {
    if (seq !== state.ytm.seq) return false;
    if (!append) {
      state.ytm.items = [];
      state.ytm.hasMore = false;
      ytmSetStatus('error', (e && e.message) || String(e));
    } else {
      toast((e && e.message) || 'Không tải được trang tiếp theo.', 4500);
      ytmRender();
    }
    return false;
  } finally {
    if (seq === state.ytm.seq) { state.ytm.loading = false; state.ytm.loadingMore = false; }
  }
}
function ytmLoadMore() {
  if (state.ytm.loading || state.ytm.loadingMore || !state.ytm.hasMore) return Promise.resolve(false);
  return ytmRun(state.ytm.kind, state.ytm.arg, state.ytm.page + 1, true);
}
function ytmEnsureLoaded() {
  if (state.ytm.loaded || state.ytm.loading) return;
  if (!ytmBase()) return;
  ytmLoadFeed(state.ytm.tab || 'trending');
}
function ytmLoadFeed(tab, btn) {
  const name = tab || 'trending';
  state.ytm.tab = name;
  ytmSetActiveTab(name);
  if (btn && $('ytmQuery')) $('ytmQuery').value = '';
  const q = btn ? '' : (($('ytmQuery') && $('ytmQuery').value) || '').trim();
  if (q) {
    state.ytm.query = q;
    ytmRun('search', q, 0, false);
  } else {
    state.ytm.query = '';
    ytmRun('feed', name, 0, false);
  }
}
function ytmSearch(event) {
  if (event) event.preventDefault();
  const q = (($('ytmQuery') && $('ytmQuery').value) || '').trim();
  if (!q) { toast('Nhập tên bài hát hoặc ca sĩ.'); return; }
  state.ytm.query = q;
  ytmRun('search', q, 0, false);
}
async function saveYtmServer() {
  const inp = $('ytmServer');
  if (!inp) return;
  const v = ytmNormalizeServer(inp.value);
  if (!v) {
    toast('Nhập IP (vd 192.168.0.5) hoặc link Cloudflare hợp lệ.');
    return;
  }
  inp.value = v;
  try {
    await apiPost('/api/control', { action: 'ytm_server', value: v }, 10000);
    inp.dataset.dirty = '0';
    if (state.lastState) state.lastState.ytmServer = v;
    ytmCancelQueue();
    state.ytm.items = []; state.ytm.loaded = false; state.ytm.activeId = ''; state.ytm.page = 0; state.ytm.hasMore = false;
    ytmSetStatus('loading', 'Đang kiểm tra kết nối YTMusicServer…');
    try {
      const st = await ytmApi('/api/status', { timeoutMs: 8500 });
      if (state.lastState && st && st.activeBase) state.lastState.ytmActive = st.activeBase;
      toast('Đã kết nối máy chủ nhạc.');
    } catch (ce) {
      const msg = (ce && ce.message) || 'Không kết nối được máy chủ nhạc.';
      ytmSetStatus('error', msg);
      toast(msg, 4500);
      return;
    }
    if (state.ytm.query) ytmRun('search', state.ytm.query, 0, false);
    else ytmLoadFeed(state.ytm.tab || 'trending');
  } catch (e) {
    toast((e && e.message) || 'Không lưu được máy chủ.', 4500);
  }
}
function ytmCancelQueue() {
  const q = state.ytm.queue;
  if (q && q.timer) { clearTimeout(q.timer); q.timer = null; }
  state.ytm.queue = { active: false, index: -1, id: '', sawPlaying: false, timer: null };
}
function ytmPlayTrack(index) {
  const t = state.ytm.items[index];
  if (!t) return;
  const streamUrl = ytmAbs(t.streamUrl || ('/stream/' + encodeURIComponent(t.id) + '.mp3'));
  const downloadUrl = ytmAbs(t.downloadUrl || ('/download/' + encodeURIComponent(t.id) + '.mp3'));
  const lyricUrl = ytmAbs(t.lyricsUrl || ('/lyrics/' + encodeURIComponent(t.id) + '.lrc'));
  const coverUrl = ytmAbs(t.coverUrl || ('/cover/' + encodeURIComponent(t.id) + '.jpg?size=256'));
  if (!/^https?:\/\//i.test(streamUrl)) { toast('Chưa cấu hình máy chủ YTMusicServer.'); return; }
  const seq = ++state.ytm.playSeq;
  const prev = state.ytm.queue;
  if (prev && prev.timer) clearTimeout(prev.timer);
  // Update the active queue item immediately so rapid clicks replace the
  // previous selection instead of letting a stale auto-next timer fire.
  state.ytm.activeId = t.id;
  state.ytm.queue = { active: true, index: index, id: t.id, sawPlaying: false, timer: null };
  document.querySelectorAll('.ytm-item').forEach(el => {
    el.classList.toggle('active', el.getAttribute('data-ytm-index') === String(index));
  });
  cmd('url', {
    url: streamUrl, name: t.title || 'YouTube Music', artist: t.artist || '',
    saveUrl: downloadUrl, lyricUrl: lyricUrl, coverUrl: coverUrl
  }).then(() => {
    if (seq !== state.ytm.playSeq) return;
    toast('Đang phát: ' + (t.title || 'YouTube Music'));
  }).catch(() => {});
}
function ytmHandleState(s) {
  const q = state.ytm.queue;
  if (!q || !q.active || !s) return;
  if (s.playing && s.ytm) {
    q.sawPlaying = true;
    if (q.timer) { clearTimeout(q.timer); q.timer = null; }
    return;
  }
  // The firmware advances the YTM queue itself when a track ends. Do not
  // schedule a second auto-next here: during rapid switching a transient
  // !playing poll would skip a track or send duplicate play commands.
  if (s.playing && !s.ytm) {
    state.ytm.activeId = '';
    ytmCancelQueue();
    document.querySelectorAll('.ytm-item.active').forEach(el => el.classList.remove('active'));
  }
}
async function ytmQueueAdvance() {
  const q = state.ytm.queue;
  if (!q || !q.active) return;
  let next = q.index + 1;
  if (next >= state.ytm.items.length) {
    if (!state.ytm.hasMore) { ytmCancelQueue(); ytmRender(); return; }
    await ytmLoadMore();
    next = q.index + 1;
    if (next >= state.ytm.items.length) { ytmCancelQueue(); ytmRender(); return; }
  }
  if (state.ytm.items[next]) ytmPlayTrack(next);
  else { ytmCancelQueue(); ytmRender(); }
}
function ytmSaveTrack(index) {
  const t = state.ytm.items[index];
  if (!t) return;
  if (state.save.active) { toast('Đang có tác vụ lưu khác. Đợi hoàn tất rồi thử lại.'); return; }
  if (!state.lastState || !state.lastState.sd) { toast('Chưa gắn thẻ SD.'); return; }
  const downloadUrl = ytmAbs(t.downloadUrl || ('/download/' + encodeURIComponent(t.id) + '.mp3'));
  if (!/^https?:\/\//i.test(downloadUrl)) { toast('Chưa cấu hình máy chủ YTMusicServer.'); return; }
  const lyricUrl = ytmAbs(t.lyricsUrl || ('/lyrics/' + encodeURIComponent(t.id) + '.lrc'));
  const coverUrl = ytmAbs(t.coverUrl || ('/cover/' + encodeURIComponent(t.id) + '.jpg?size=256'));
  let base = sanitizeFatClient((t.artist ? t.artist + ' - ' : '') + (t.title || t.id));
  if (!base) base = sanitizeFatClient(t.id || 'audio');
  base = ytmTruncateUtf8(base, 92);
  const suggestedName = ensureSaveExt(base, '.mp3');
  openSaveSheet({
    url: downloadUrl, title: t.title || t.id, artist: t.artist || '',
    suggestedName: suggestedName, hasLyric: !!t.id, lyricUrl: lyricUrl,
    hasCover: true, coverUrl: coverUrl
  });
}
function ytmInit() {
  const box = $('ytmResults');
  if (box) {
    box.addEventListener('click', e => {
      const play = e.target.closest('[data-ytm-play]');
      if (play) { ytmPlayTrack(Number(play.getAttribute('data-ytm-play'))); return; }
      const save = e.target.closest('[data-ytm-save]');
      if (save) ytmSaveTrack(Number(save.getAttribute('data-ytm-save')));
      const next = e.target.closest('[data-ytm-next]');
      if (next) ytmLoadMore();
    });
  }
  const srv = $('ytmServer');
  if (srv) {
    srv.addEventListener('input', () => { srv.dataset.dirty = '1'; });
    srv.addEventListener('keydown', e => {
      if (e.key === 'Enter') { e.preventDefault(); saveYtmServer(); }
    });
  }
}
</script>
</body>
</html>)adminhtml";
