#include "WebTemplates.h"

namespace WebTemplates {

const char kLoginHtml[] = R"rawliteral(
<!DOCTYPE html>
<html lang="de">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<link rel="icon" href="data:,">
<title>%GUI_NAME% – Login</title>
<style>
  :root { --bg:#070a10; --card:rgba(17,23,36,0.82); --accent:#e11d48; --accent2:#fb7185; --text:#f1f5f9; --muted:#94a3b8; }
  * { box-sizing:border-box; }
  body {
    margin:0; padding:20px; min-height:100vh; font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif;
    color:var(--text); display:flex; align-items:center; justify-content:center; overflow-x:hidden;
    background:
      radial-gradient(circle at 18% 20%, rgba(225,29,72,0.22), transparent 45%),
      radial-gradient(circle at 82% 80%, rgba(14,165,233,0.16), transparent 45%),
      linear-gradient(rgba(255,255,255,0.025) 1px, transparent 1px),
      linear-gradient(90deg, rgba(255,255,255,0.025) 1px, transparent 1px),
      var(--bg);
    background-size:auto,auto,32px 32px,32px 32px,auto;
  }
  .login-card {
    position:relative; width:100%; max-width:400px; padding:34px 28px 28px; border-radius:20px;
    background:var(--card); backdrop-filter:blur(16px); -webkit-backdrop-filter:blur(16px);
    border:1px solid rgba(255,255,255,0.1); box-shadow:0 24px 60px rgba(0,0,0,0.6), inset 0 1px 0 rgba(255,255,255,0.12);
    text-align:center; animation:cardIn .45s cubic-bezier(.16,1,.3,1);
  }
  @keyframes cardIn { from{opacity:0;transform:translateY(14px) scale(.98)} to{opacity:1;transform:none} }
  .login-logo {
    width:72px; height:58px; margin:0 auto 14px; border-radius:16px;
    background:linear-gradient(135deg, rgba(225,29,72,0.95), rgba(159,18,57,0.95));
    border:1.5px solid rgba(255,255,255,0.35); display:flex; align-items:center; justify-content:center;
    box-shadow:0 10px 28px rgba(225,29,72,0.38); position:relative;
  }
  .login-logo::after {
    content:""; position:absolute; inset:-6px; border-radius:20px; border:1px solid rgba(225,29,72,0.35);
    animation:pulseRing 2.6s ease-out infinite;
  }
  @keyframes pulseRing { 0%{opacity:.7;transform:scale(.96)} 70%,100%{opacity:0;transform:scale(1.14)} }
  h2 { margin:0 0 4px; font-size:1.45rem; letter-spacing:-0.02em; }
  .sub { display:inline-block; padding:3px 10px; border-radius:999px; background:rgba(255,255,255,0.06); color:var(--muted); font-size:0.78rem; letter-spacing:0.04em; margin-bottom:18px; }
  .error { background:rgba(239,68,68,0.18); border:1px solid rgba(239,68,68,0.45); color:#fecaca; padding:10px 12px; border-radius:10px; margin-bottom:14px; font-size:0.9rem; }
  label { display:block; text-align:left; margin-top:14px; font-size:0.84rem; font-weight:600; color:var(--muted); text-transform:uppercase; letter-spacing:0.05em; }
  .pw-wrap { position:relative; }
  input {
    width:100%; padding:12px 14px; margin-top:6px; border:1px solid rgba(255,255,255,0.12); border-radius:10px;
    background:rgba(9,13,22,0.75); color:var(--text); font-size:16px; transition:border-color .2s, box-shadow .2s;
  }
  input:focus { outline:none; border-color:var(--accent2); box-shadow:0 0 0 3px rgba(225,29,72,0.22); }
  .pw-btn {
    position:absolute; right:8px; top:50%; transform:translateY(-38%); width:auto; margin:0; padding:6px 8px;
    background:transparent; border:0; color:var(--muted); cursor:pointer; font-size:14px; border-radius:8px;
  }
  .pw-btn:hover { color:var(--text); background:rgba(255,255,255,0.08); }
  button[type="submit"] {
    margin-top:24px; padding:14px 20px; width:100%; border:0; border-radius:12px; cursor:pointer;
    background:linear-gradient(135deg, var(--accent), #be123c); color:#fff; font-size:16px; font-weight:700;
    letter-spacing:0.02em; box-shadow:0 10px 24px rgba(225,29,72,0.35); transition:transform .15s, filter .2s;
  }
  button[type="submit"]:hover { filter:brightness(1.08); }
  button[type="submit"]:active { transform:translateY(1px) scale(.99); }
</style>
</head>
<body>
<div class="login-card">
  <div class="login-logo"><svg viewBox="0 0 32 24" width="38" height="28" fill="none" stroke="#fff" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><rect x="3" y="3" width="10" height="18" rx="1"/><circle cx="10.5" cy="12" r="1" fill="#fff" stroke="none"/><line x1="1" y1="21" x2="15" y2="21"/><rect x="18" y="5" width="11" height="11" rx="1"/><line x1="23.5" y1="5" x2="23.5" y2="16"/><line x1="18" y1="10.5" x2="29" y2="10.5"/><line x1="16.5" y1="18" x2="30.5" y2="18"/></svg></div>
  <h2>%GUI_NAME%</h2>
  <div class="sub">%HOSTNAME%</div>
  <form method="POST" action="/login">
%LOGIN_ERROR%
    <label>Benutzername</label>
    <input type="text" name="web_user" autocomplete="username" required>
    <label>Passwort</label>
    <div class="pw-wrap">
      <input type="password" id="lpw" name="web_pass" autocomplete="current-password" required style="padding-right:42px;">
      <button type="button" class="pw-btn" onclick="var i=document.getElementById('lpw');i.type=i.type==='password'?'text':'password'" title="Passwort anzeigen">&#128065;</button>
    </div>
    <button type="submit">System entsperren</button>
  </form>
</div>
</body>
</html>
)rawliteral";

const char kMainHtml[] = R"rawliteral(
<!DOCTYPE html>
<html lang="de">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<link rel="icon" href="data:,">
<title>%GUI_NAME%</title>
<style>
  :root {
    --bg: #070a10;
    --card: rgba(16, 22, 34, 0.80);
    --card-solid: #101622;
    --surface: rgba(255, 255, 255, 0.045);
    --border: rgba(255, 255, 255, 0.09);
    --accent: #e11d48;
    --accent-glow: rgba(225, 29, 72, 0.35);
    --accent-soft: rgba(225, 29, 72, 0.16);
    --ok: #10b981;
    --warn: #f59e0b;
    --err: #ef4444;
    --text: #f1f5f9;
    --muted: #94a3b8;
  }
  body.th-cyan { --accent:#0ea5e9; --accent-glow:rgba(14,165,233,.35); --accent-soft:rgba(14,165,233,.16); }
  body.th-emerald { --accent:#10b981; --accent-glow:rgba(16,185,129,.35); --accent-soft:rgba(16,185,129,.16); }
  body.th-amber { --accent:#f59e0b; --accent-glow:rgba(245,158,11,.35); --accent-soft:rgba(245,158,11,.16); }
  * { box-sizing:border-box; }
  body {
    margin:0; min-height:100vh; font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,Helvetica,Arial,sans-serif;
    color:var(--text); line-height:1.5;
    background:
      radial-gradient(circle at 12% 10%, var(--accent-soft), transparent 42%),
      radial-gradient(circle at 88% 18%, rgba(56,189,248,0.10), transparent 40%),
      linear-gradient(rgba(255,255,255,0.02) 1px, transparent 1px),
      linear-gradient(90deg, rgba(255,255,255,0.02) 1px, transparent 1px),
      var(--bg);
    background-size:auto,auto,36px 36px,36px 36px,auto;
    background-attachment:fixed;
  }
  header {
    position:sticky; top:0; z-index:120;
    background:rgba(10,14,23,0.82); backdrop-filter:blur(16px); -webkit-backdrop-filter:blur(16px);
    border-bottom:1px solid var(--border); box-shadow:0 8px 30px rgba(0,0,0,0.35);
    padding:10px 18px; display:flex; align-items:center; justify-content:space-between; gap:12px;
  }
  .hdr-left { display:flex; align-items:center; gap:12px; min-width:0; }
  .logo {
    width:50px; height:40px; border-radius:12px; flex-shrink:0;
    background:linear-gradient(135deg, var(--accent), rgba(15,23,42,0.9));
    border:1.5px solid rgba(255,255,255,0.3); box-shadow:0 4px 18px var(--accent-glow);
    display:flex; align-items:center; justify-content:center; transition:box-shadow .3s, transform .2s;
  }
  .logo.alarm { animation:pulseAlarm 1.4s infinite; }
  @keyframes pulseAlarm { 0%,100%{box-shadow:0 0 0 0 rgba(239,68,68,.7)} 50%{box-shadow:0 0 0 10px rgba(239,68,68,0)} }
  .title-wrap { min-width:0; }
  .title { font-size:1.12rem; font-weight:700; letter-spacing:-0.01em; white-space:nowrap; overflow:hidden; text-overflow:ellipsis; }
  .hdr-sub { display:flex; align-items:center; gap:8px; font-size:0.75rem; color:var(--muted); }
  .live-pill { display:inline-flex; align-items:center; gap:5px; padding:1px 8px; border-radius:999px; background:rgba(16,185,129,0.14); color:#6ee7b7; border:1px solid rgba(16,185,129,0.3); font-weight:600; }
  .live-pill.offline { background:rgba(239,68,68,0.18); color:#fca5a5; border-color:rgba(239,68,68,0.4); }
  .dot { width:7px; height:7px; border-radius:50%; background:currentColor; animation:blink 2s infinite; }
  @keyframes blink { 0%,100%{opacity:1} 50%{opacity:.3} }
  .hdr-right { display:flex; align-items:center; gap:8px; flex-shrink:0; }
  .th-dots { display:flex; gap:6px; padding:5px 8px; border-radius:999px; background:var(--surface); border:1px solid var(--border); }
  .th-dot { width:14px; height:14px; border-radius:50%; border:2px solid rgba(255,255,255,0.45); cursor:pointer; padding:0; transition:transform .15s; }
  .th-dot:hover { transform:scale(1.2); }
  nav {
    display:flex; gap:6px; padding:10px 14px; overflow-x:auto; -webkit-overflow-scrolling:touch;
    background:rgba(12,17,28,0.75); backdrop-filter:blur(12px); border-bottom:1px solid var(--border);
  }
  nav button {
    flex:0 0 auto; display:inline-flex; align-items:center; gap:7px; padding:9px 13px;
    background:transparent; color:var(--muted); border:1px solid transparent; border-radius:10px;
    font-size:0.88rem; font-weight:600; cursor:pointer; transition:all .18s ease; white-space:nowrap;
  }
  nav button svg { width:15px; height:15px; flex-shrink:0; opacity:.85; }
  nav button:hover { background:var(--surface); color:var(--text); }
  nav button.active { background:var(--accent); color:#fff; box-shadow:0 4px 16px var(--accent-glow); }
  nav button.active svg { opacity:1; }
  nav button.nav-sep { margin-left:auto; }
  nav button.nav-danger:hover { background:rgba(239,68,68,0.16); color:#fca5a5; border-color:rgba(239,68,68,0.3); }
  .nav-badge { font-size:0.68rem; padding:1px 5px; border-radius:6px; background:rgba(255,255,255,0.1); color:var(--muted); }
  .container { max-width:1040px; margin:20px auto 40px; padding:0 16px; }
  .tab { animation:tabIn .28s cubic-bezier(.16,1,.3,1); }
  @keyframes tabIn { from{opacity:0;transform:translateY(8px)} to{opacity:1;transform:none} }
  .card {
    background:var(--card); backdrop-filter:blur(14px); -webkit-backdrop-filter:blur(14px);
    border:1px solid var(--border); border-radius:18px; padding:22px;
    box-shadow:0 16px 40px rgba(0,0,0,0.38), inset 0 1px 0 rgba(255,255,255,0.07);
    margin-bottom:18px;
  }
  h2 { margin:0 0 14px; font-size:1.18rem; font-weight:700; display:flex; align-items:center; gap:10px; border-bottom:1px solid var(--border); padding-bottom:12px; }
  h3 { margin:18px 0 8px; font-size:1rem; color:#e2e8f0; }
  p { color:var(--muted); font-size:0.92rem; }
  .hint { color:var(--muted); font-size:0.88rem; }
  .hidden { display:none !important; }

  /* Digital Twin Hero */
  .twin-hero {
    display:grid; grid-template-columns:1.15fr 1fr; gap:18px; align-items:center;
    background:linear-gradient(135deg, rgba(16,24,40,0.92), rgba(11,16,28,0.95));
    border:1px solid var(--border); border-radius:18px; padding:20px; margin-bottom:18px;
    box-shadow:0 18px 46px rgba(0,0,0,0.45), inset 0 1px 0 rgba(255,255,255,0.08);
  }
  .twin-stage {
    position:relative; background:radial-gradient(circle at 50% 45%, rgba(56,189,248,0.08), rgba(7,10,16,0.7));
    border:1px solid var(--border); border-radius:14px; padding:14px; overflow:hidden;
  }
  .twin-svg { width:100%; max-height:205px; display:block; }
  .twin-stage.in2-open, .twin-stage.in3-open { border-color:rgba(239,68,68,0.55); box-shadow:inset 0 0 28px rgba(239,68,68,0.14); }
  .twin-anim-door { transform-box:fill-box; transform-origin:left center; transition:transform .55s cubic-bezier(.22,1,.36,1); }
  .twin-stage.in2-open #twin_in2_slot .twin-anim-door,
  .twin-stage.in3-open #twin_in3_slot .twin-anim-door { transform:perspective(220px) rotateY(-46deg); }
  .twin-anim-win { transform-box:fill-box; transform-origin:center bottom; transition:transform .55s cubic-bezier(.22,1,.36,1); }
  .twin-stage.in2-open #twin_in2_slot .twin-anim-win,
  .twin-stage.in3-open #twin_in3_slot .twin-anim-win { transform:perspective(220px) rotateX(24deg); }
  .twin-anim-gate { transform-box:fill-box; transition:transform .55s cubic-bezier(.22,1,.36,1); }
  .twin-stage.in2-open #twin_in2_slot .twin-anim-gate,
  .twin-stage.in3-open #twin_in3_slot .twin-anim-gate { transform:translateY(-22px); }
  .twin-anim-lever { transform-box:fill-box; transform-origin:left center; transition:transform .35s cubic-bezier(.22,1,.36,1); }
  .twin-stage.in2-open #twin_in2_slot .twin-anim-lever,
  .twin-stage.in3-open #twin_in3_slot .twin-anim-lever { transform:rotate(24deg); }
  .twin-stage.in2-open #twin_in2_slot .twin-stroke,
  .twin-stage.in3-open #twin_in3_slot .twin-stroke { stroke:#f87171; }
  .twin-stage.in2-open #twin_in2_slot .twin-fill,
  .twin-stage.in3-open #twin_in3_slot .twin-fill { stroke:#f87171; fill:rgba(239,68,68,0.22); }
  .twin-stage.in2-open #twin_in2_slot .twin-dot,
  .twin-stage.in3-open #twin_in3_slot .twin-dot { fill:#ef4444; }
  .twin-wave { opacity:0; transition:opacity .3s; }
  .twin-stage.in2-open #twin_in2_slot .twin-wave,
  .twin-stage.in3-open #twin_in3_slot .twin-wave,
  .twin-stage.out-on .twin-wave { opacity:1; animation:wavePulse 1.5s infinite; }
  @keyframes wavePulse { 0%{opacity:.85;transform:scale(.95)} 100%{opacity:0;transform:scale(1.18)} }
  .twin-beacon { fill:#334155; transition:fill .25s; }
  .twin-stage.out-on .twin-beacon { fill:#ef4444; filter:drop-shadow(0 0 8px #ef4444); animation:blink .8s infinite; }
  .twin-info { display:flex; flex-direction:column; gap:12px; }
  .sec-banner {
    display:inline-flex; align-items:center; gap:9px; padding:8px 14px; border-radius:12px; font-weight:700; font-size:0.95rem;
    background:rgba(16,185,129,0.14); border:1px solid rgba(16,185,129,0.35); color:#6ee7b7; width:fit-content;
  }
  .sec-banner.alarm { background:rgba(239,68,68,0.18); border-color:rgba(239,68,68,0.5); color:#fecaca; animation:pulseAlarm 1.5s infinite; }
  .twin-pills { display:grid; grid-template-columns:1fr 1fr; gap:10px; }
  .tpill { background:var(--surface); border:1px solid var(--border); border-radius:12px; padding:10px 12px; }
  .tpill small { display:block; color:var(--muted); font-size:0.74rem; text-transform:uppercase; letter-spacing:.05em; }
  .tpill strong { font-size:0.95rem; display:flex; align-items:center; gap:6px; margin-top:2px; }
  .contact-type { display:flex; align-items:center; gap:7px; margin-top:8px; color:var(--muted); font-size:0.78rem; }
  .contact-diagram { width:48px; height:22px; color:var(--text); flex-shrink:0; }
  .sdot { width:8px; height:8px; border-radius:50%; background:var(--muted); display:inline-block; flex-shrink:0; }
  .sdot.ok { background:var(--ok); box-shadow:0 0 8px var(--ok); }
  .sdot.err { background:var(--err); box-shadow:0 0 8px var(--err); }
  .sdot.warn { background:var(--warn); box-shadow:0 0 8px var(--warn); }

  /* Telemetry Gauges & Matrix */
  .kpi-grid { display:grid; grid-template-columns:repeat(auto-fit, minmax(215px,1fr)); gap:14px; margin-bottom:18px; }
  .kpi {
    background:var(--card); backdrop-filter:blur(12px); border:1px solid var(--border); border-radius:16px; padding:16px;
    display:flex; align-items:center; gap:14px; box-shadow:0 10px 28px rgba(0,0,0,0.28);
  }
  .gauge { width:64px; height:64px; flex-shrink:0; position:relative; }
  .gauge svg { width:64px; height:64px; transform:rotate(-90deg); }
  .gauge-bg { fill:none; stroke:rgba(255,255,255,0.08); stroke-width:6; }
  .gauge-val { fill:none; stroke:var(--accent); stroke-width:6; stroke-linecap:round; stroke-dasharray:157; stroke-dashoffset:157; transition:stroke-dashoffset .6s ease, stroke .3s; }
  .gauge-txt { position:absolute; inset:0; display:flex; align-items:center; justify-content:center; font-size:0.78rem; font-weight:700; }
  .kpi-body { min-width:0; flex:1; }
  .kpi-lbl { font-size:0.74rem; text-transform:uppercase; letter-spacing:.06em; color:var(--muted); }
  .kpi-main { font-size:0.96rem; font-weight:700; white-space:nowrap; overflow:hidden; text-overflow:ellipsis; margin-top:2px; }
  .kpi-sub { font-size:0.78rem; color:var(--muted); margin-top:2px; overflow-wrap:anywhere; }
  .eco-chip { display:inline-flex; align-items:center; gap:4px; margin-top:4px; padding:2px 8px; border-radius:999px; font-size:0.74rem; font-weight:600; background:rgba(16,185,129,0.14); color:#6ee7b7; border:1px solid rgba(16,185,129,0.28); }

  .matrix { display:grid; grid-template-columns:repeat(3, minmax(0,1fr)); gap:12px; }
  .m-tile { background:var(--surface); border:1px solid var(--border); border-radius:12px; padding:12px 14px; overflow-wrap:anywhere; }
  .m-tile b { display:flex; align-items:center; gap:7px; font-size:0.8rem; color:var(--muted); text-transform:uppercase; letter-spacing:.04em; margin-bottom:4px; }
  .m-tile span { font-size:0.9rem; color:var(--text); }

  /* Forms & Toggle Switches */
  label { display:block; margin-top:15px; font-weight:600; font-size:0.86rem; color:#cbd5e1; }
  input, textarea, select {
    width:100%; padding:11px 13px; margin-top:6px; border:1px solid var(--border); border-radius:10px;
    background:rgba(8,12,20,0.75); color:var(--text); font-size:15px; transition:border-color .2s, box-shadow .2s;
  }
  input:focus, textarea:focus, select:focus { outline:none; border-color:var(--accent); box-shadow:0 0 0 3px var(--accent-soft); }
  textarea { resize:vertical; min-height:110px; }
  .sw { display:flex; align-items:center; gap:12px; margin-top:14px; cursor:pointer; font-weight:500; color:var(--text); user-select:none; }
  .sw input { position:absolute; opacity:0; width:0; height:0; margin:0; }
  .sl {
    position:relative; width:44px; height:24px; border-radius:999px; flex-shrink:0;
    background:rgba(255,255,255,0.14); border:1px solid var(--border); transition:background .2s, border-color .2s;
  }
  .sl::after {
    content:""; position:absolute; top:2px; left:2px; width:18px; height:18px; border-radius:50%;
    background:#fff; box-shadow:0 2px 6px rgba(0,0,0,0.4); transition:transform .22s cubic-bezier(.22,1,.36,1);
  }
  .sw input:checked + .sl { background:var(--accent); border-color:var(--accent); }
  .sw input:checked + .sl::after { transform:translateX(20px); }

  button.action {
    margin-top:22px; padding:12px 20px; width:100%; border:0; border-radius:11px; cursor:pointer;
    background:linear-gradient(135deg, var(--accent), rgba(15,23,42,0.5)); background-color:var(--accent);
    color:#fff; font-size:15px; font-weight:700; box-shadow:0 6px 20px var(--accent-glow); transition:transform .12s, filter .2s;
  }
  button.action:hover { filter:brightness(1.1); }
  button.action:active { transform:translateY(1px); }
  button.action:disabled { opacity:.55; cursor:not-allowed; }
  button.btn-sec { background:rgba(255,255,255,0.08); box-shadow:none; border:1px solid var(--border); }
  button.btn-sec:hover { background:rgba(255,255,255,0.14); }

  /* WiFi Scan List */
  #wifi_list { margin-top:8px; max-height:220px; overflow-y:auto; border-radius:12px; background:rgba(8,12,20,0.85); border:1px solid var(--border); }
  #wifi_list:empty { display:none; }
  .wf-row { display:flex; align-items:center; justify-content:space-between; padding:10px 14px; border-bottom:1px solid var(--border); cursor:pointer; transition:background .15s; }
  .wf-row:hover { background:var(--accent-soft); }
  .wf-bars { display:inline-flex; align-items:flex-end; gap:2px; height:14px; margin-right:8px; }
  .wf-bars i { display:block; width:3px; border-radius:2px; background:rgba(255,255,255,0.18); }
  .wf-bars i.on { background:var(--ok); }

  /* Events */
  .ev-bar { display:flex; gap:10px; align-items:center; flex-wrap:wrap; margin-bottom:14px; }
  .ev-bar select, .ev-bar input, .ev-bar button { width:auto; margin:0; }
  .ev-bar input { flex:1; min-width:160px; }
  .ev-wrap { overflow-x:auto; border:1px solid var(--border); border-radius:12px; }
  #ev_table { width:100%; border-collapse:collapse; font-size:0.88rem; }
  #ev_table th { background:rgba(255,255,255,0.04); color:var(--muted); font-size:0.76rem; text-transform:uppercase; letter-spacing:.05em; }
  #ev_table th, #ev_table td { text-align:left; padding:9px 12px; border-bottom:1px solid var(--border); vertical-align:top; }
  #ev_table td.ev-time { white-space:nowrap; color:var(--muted); font-variant-numeric:tabular-nums; }
  #ev_table tr.ev-l2 td:last-child { color:#fca5a5; }
  #ev_table tr.ev-l1 td:last-child { color:#86efac; }
  .ev-cat { display:inline-block; padding:2px 8px; border-radius:999px; font-size:0.76rem; font-weight:600; background:var(--surface); border:1px solid var(--border); }

  /* Camera & OTA */
  .cam-wrap { background:#05070c; border:1px solid var(--border); border-radius:14px; overflow:hidden; display:flex; align-items:center; justify-content:center; min-height:220px; margin-top:12px; }
  #cam_img { display:block; max-width:100%; height:auto; }
  .cam-bar { display:flex; gap:10px; align-items:center; flex-wrap:wrap; margin-top:12px; }
  .cam-bar button { margin-top:0; }
  .ota-prog { height:8px; border-radius:999px; background:rgba(255,255,255,0.08); overflow:hidden; margin-top:10px; }
  #ota_bar { height:100%; width:0%; background:linear-gradient(90deg, var(--accent), #38bdf8); transition:width .2s; }

  /* Toast & Modal */
  #toast {
    position:fixed; bottom:22px; right:22px; z-index:2500; padding:12px 18px; border-radius:12px;
    background:rgba(16,24,40,0.95); backdrop-filter:blur(12px); border:1px solid var(--ok); color:#d1fae5;
    box-shadow:0 14px 34px rgba(0,0,0,0.5); font-weight:600; font-size:0.9rem;
    opacity:0; transform:translateY(12px); pointer-events:none; transition:all .25s ease;
  }
  #toast.show { opacity:1; transform:none; }
  .modal { display:none; position:fixed; inset:0; background:rgba(3,6,12,0.76); backdrop-filter:blur(6px); align-items:center; justify-content:center; z-index:2000; padding:16px; }
  .modal-content { background:var(--card-solid); padding:26px; border-radius:18px; text-align:center; box-shadow:0 24px 60px rgba(0,0,0,0.65); max-width:380px; width:100%; border:1px solid var(--border); }
  .modal h3 { margin:0 0 16px; color:var(--text); font-size:1.05rem; line-height:1.45; }
  #modal-buttons { display:flex; gap:10px; justify-content:center; }
  #modal-buttons button { margin:0; padding:10px 22px; background:var(--accent); color:#fff; border:0; border-radius:10px; cursor:pointer; font-size:15px; font-weight:600; }

  @media (min-width: 700px) { button.action { width:auto; min-width:150px; } }
  @media (max-width: 820px) { .twin-hero, .kpi-grid, .matrix { grid-template-columns:1fr; } }
  @media (max-width: 599px) {
    header { padding:10px 12px; }
    .th-dots { display:none; }
    nav { display:grid; grid-template-columns:repeat(3, minmax(0,1fr)); gap:6px; padding:8px 10px; }
    nav button { justify-content:center; padding:9px 6px; font-size:0.8rem; }
    nav button.nav-sep { margin-left:0; }
    .container { margin:14px auto; padding:0 10px; }
    .card { padding:16px; }
  }
</style>
<script>
function setTheme(t) {
  document.body.className = t ? ('th-' + t) : '';
  try { localStorage.setItem('du_theme', t); } catch (e) {}
}
(function() {
  try { var t = localStorage.getItem('du_theme'); if (t) document.addEventListener('DOMContentLoaded', () => setTheme(t)); } catch (e) {}
})();
function showTab(id) {
  document.querySelectorAll('.tab').forEach(t => t.classList.add('hidden'));
  document.getElementById(id).classList.remove('hidden');
  document.querySelectorAll('nav button').forEach(b => b.classList.remove('active'));
  document.getElementById('btn_' + id).classList.add('active');
  if (id === 'history') loadEvents();
  if (id === 'camera') startCamPreview();
  else stopCamPreview();
}
var apiChain = Promise.resolve();
function apiFetch(url, opts) {
  var retryable = !opts || !opts.method || opts.method.toUpperCase() === 'GET';
  var request = retry => fetch(url, opts).then(r => {
    if (r.status === 401) { window.location.replace('/'); throw new Error('401'); }
    return r;
  }).catch(e => {
    if (e && e.message === '401') throw e;
    if (retryable && retry < 1) return new Promise(res => setTimeout(res, 250)).then(() => request(retry + 1));
    throw e;
  });
  var run = () => request(0);
  var p = apiChain.then(run, run);
  apiChain = p.catch(() => {});
  return p;
}
var camLive = true, camTimer = null, camInFlight = false;
function camTabActive() { return !document.hidden && !document.getElementById('camera').classList.contains('hidden'); }
function loadCamSnapshot() {
  if (camInFlight || !camTabActive()) return;
  if (statusLoading || eventsLoading) { camTimer = setTimeout(loadCamSnapshot, 250); return; }
  camInFlight = true;
  var img = document.getElementById('cam_img'), st = document.getElementById('cam_status'), hadError = false;
  apiFetch('/camera/snapshot?t=' + Date.now())
    .then(r => {
      if (!r.ok) throw new Error('HTTP ' + r.status);
      return r.blob();
    })
    .then(blob => {
      var prev = img.dataset.url, url = URL.createObjectURL(blob);
      img.dataset.url = url; img.src = url;
      if (prev) URL.revokeObjectURL(prev);
      st.innerText = 'Aktiv (' + Math.round(blob.size / 1024) + ' KB, ' + new Date().toLocaleTimeString('de-DE') + ')';
    })
    .catch(e => { hadError = true; st.innerText = 'Kamera nicht bereit (' + e.message + ')'; })
    .finally(() => {
      camInFlight = false;
      if (camLive && camTabActive()) camTimer = setTimeout(loadCamSnapshot, hadError ? 3000 : 900);
    });
}
function startCamPreview() { stopCamPreview(); if (camTabActive()) loadCamSnapshot(); }
function stopCamPreview() { if (camTimer) { clearTimeout(camTimer); camTimer = null; } }
function toggleCamLive() {
  camLive = !camLive;
  document.getElementById('btn_cam_live').innerText = camLive ? 'Live-Vorschau pausieren' : 'Live-Vorschau starten';
  if (camLive) startCamPreview(); else stopCamPreview();
}
document.addEventListener('visibilitychange', () => { if (camLive && camTabActive()) startCamPreview(); else stopCamPreview(); });

function fmtUptime(s) {
  var d = Math.floor(s / 86400), h = Math.floor(s % 86400 / 3600), m = Math.floor(s % 3600 / 60);
  var p = (n) => (n < 10 ? '0' : '') + n;
  return (d ? d + 'd ' : '') + p(h) + ':' + p(m) + ':' + p(s % 60);
}
var lastEventsKey = '', eventsLoading = false;
function loadEvents() {
  if (eventsLoading) return;
  if (statusLoading || camInFlight) { setTimeout(loadEvents, 300); return; }
  eventsLoading = true;
  apiFetch('/events?t=' + Date.now())
    .then(r => {
      if (!r.ok) throw new Error('HTTP ' + r.status);
      return r.json();
    })
    .then(j => {
      var cat = document.getElementById('ev_filter').value;
      var q = (document.getElementById('ev_search').value || '').toLowerCase().trim();
      var key = cat + '|' + q + '|' + JSON.stringify([j.now > 0, j.total, j.events]);
      if (key === lastEventsKey) return;
      var body = document.getElementById('ev_body'), rows = document.createDocumentFragment(), shown = 0;
      j.events.forEach(e => {
        if (cat === 'Fehler' ? e.l !== 2 : (cat !== '' && e.c !== cat)) return;
        if (q && (e.c + ' ' + e.m).toLowerCase().indexOf(q) === -1) return;
        var tr = document.createElement('tr');
        tr.className = 'ev-l' + e.l;
        var tdTime = document.createElement('td');
        tdTime.className = 'ev-time';
        tdTime.textContent = e.t ? new Date(e.t * 1000).toLocaleString('de-DE') : ('Laufzeit ' + fmtUptime(e.u));
        var tdCat = document.createElement('td');
        var badge = document.createElement('span');
        badge.className = 'ev-cat';
        badge.textContent = e.c;
        tdCat.appendChild(badge);
        var tdMsg = document.createElement('td');
        tdMsg.textContent = e.m;
        tr.appendChild(tdTime); tr.appendChild(tdCat); tr.appendChild(tdMsg);
        rows.appendChild(tr); ++shown;
      });
      body.replaceChildren(rows);
      lastEventsKey = key;
      document.getElementById('ev_info').innerText = shown + ' angezeigt · ' + j.events.length +
        ' im Ring · ' + j.total + ' seit Start' + (j.now ? '' : ' (Laufzeit ohne NTP)');
    })
    .catch(e => { if (e && e.message === '401') return; lastEventsKey = ''; document.getElementById('ev_info').innerText = 'Fehler beim Laden: ' + e; })
    .finally(() => { eventsLoading = false; });
}
setInterval(() => { if (!document.hidden && !document.getElementById('history').classList.contains('hidden')) loadEvents(); }, 6000);

var TWIN_ICONS = {
  door: '<rect x="-33" y="-52" width="66" height="108" rx="3" stroke="rgba(255,255,255,0.3)" stroke-width="2" stroke-dasharray="4 3"/>' +
        '<g class="twin-anim-door"><rect class="twin-fill" x="-31" y="-50" width="62" height="104" rx="2" fill="rgba(56,189,248,0.08)" stroke="#38bdf8" stroke-width="2.5"/>' +
        '<rect x="-23" y="-40" width="46" height="36" rx="2" stroke="rgba(255,255,255,0.22)" stroke-width="1.5"/>' +
        '<rect x="-23" y="4" width="46" height="36" rx="2" stroke="rgba(255,255,255,0.22)" stroke-width="1.5"/>' +
        '<circle cx="21" cy="2" r="3.5" fill="#f8fafc"/></g>' +
        '<rect x="9" y="-58" width="18" height="6" rx="2" fill="#10b981"/>' +
        '<circle class="twin-wave" cx="18" cy="-55" r="14" stroke="#ef4444" stroke-width="2"/>',
  window: '<rect x="-42" y="-46" width="84" height="72" rx="4" stroke="rgba(255,255,255,0.3)" stroke-width="2"/>' +
          '<g class="twin-anim-win"><rect class="twin-fill" x="-38" y="-42" width="76" height="64" rx="2" fill="rgba(56,189,248,0.08)" stroke="#38bdf8" stroke-width="2.5"/>' +
          '<line class="twin-stroke" x1="0" y1="-42" x2="0" y2="22" stroke="#38bdf8" stroke-width="2"/>' +
          '<line class="twin-stroke" x1="-38" y1="-10" x2="38" y2="-10" stroke="#38bdf8" stroke-width="2"/></g>' +
          '<line x1="-50" y1="31" x2="50" y2="31" stroke="rgba(255,255,255,0.45)" stroke-width="3" stroke-linecap="round"/>' +
          '<circle class="twin-wave" cx="0" cy="-10" r="44" stroke="#ef4444" stroke-width="2"/>',
  gate: '<rect x="-44" y="-44" width="88" height="98" rx="4" stroke="rgba(255,255,255,0.32)" stroke-width="2"/>' +
        '<rect x="-40" y="-40" width="80" height="92" rx="2" fill="rgba(2,6,23,0.45)"/>' +
        '<g class="twin-anim-gate">' +
        '<rect class="twin-fill" x="-38" y="-38" width="76" height="19" rx="2" fill="rgba(56,189,248,0.09)" stroke="#38bdf8" stroke-width="2"/>' +
        '<rect class="twin-fill" x="-38" y="-16" width="76" height="19" rx="2" fill="rgba(56,189,248,0.09)" stroke="#38bdf8" stroke-width="2"/>' +
        '<rect class="twin-fill" x="-38" y="6" width="76" height="19" rx="2" fill="rgba(56,189,248,0.09)" stroke="#38bdf8" stroke-width="2"/>' +
        '<rect class="twin-fill" x="-38" y="28" width="76" height="20" rx="2" fill="rgba(56,189,248,0.09)" stroke="#38bdf8" stroke-width="2"/>' +
        '<line x1="-14" y1="42" x2="14" y2="42" stroke="#f8fafc" stroke-width="2.2" stroke-linecap="round"/></g>' +
        '<rect class="twin-dot" x="-9" y="-51" width="18" height="5" rx="2" fill="#10b981"/>' +
        '<circle class="twin-wave" cx="0" cy="-48" r="14" stroke="#ef4444" stroke-width="2"/>',
  switch: '<rect x="-34" y="-34" width="68" height="68" rx="14" fill="rgba(56,189,248,0.06)" stroke="rgba(255,255,255,0.3)" stroke-width="2"/>' +
          '<circle class="twin-fill" cx="0" cy="0" r="22" fill="rgba(56,189,248,0.08)" stroke="#38bdf8" stroke-width="2.2"/>' +
          '<line class="twin-stroke" x1="0" y1="-13" x2="0" y2="-1" stroke="#38bdf8" stroke-width="2.5" stroke-linecap="round"/>' +
          '<path class="twin-stroke" d="M-9 -7 A12 12 0 1 0 9 -7" stroke="#38bdf8" stroke-width="2.5" stroke-linecap="round"/>' +
          '<circle class="twin-dot" cx="0" cy="24" r="3" fill="#10b981"/>' +
          '<circle class="twin-wave" cx="0" cy="0" r="42" stroke="#ef4444" stroke-width="2"/>',
  contact: '<rect x="-44" y="-28" width="88" height="56" rx="8" fill="rgba(56,189,248,0.05)" stroke="rgba(255,255,255,0.28)" stroke-width="1.8"/>' +
           '<line x1="-44" y1="-2" x2="-22" y2="-2" stroke="#94a3b8" stroke-width="2"/>' +
           '<line x1="22" y1="-2" x2="44" y2="-2" stroke="#94a3b8" stroke-width="2"/>' +
           '<line class="twin-anim-lever twin-stroke" x1="-18" y1="-2" x2="20" y2="-19" stroke="#38bdf8" stroke-width="3" stroke-linecap="round"/>' +
           '<circle class="twin-stroke" cx="-22" cy="-2" r="4" fill="#0f172a" stroke="#38bdf8" stroke-width="2"/>' +
           '<circle class="twin-stroke" cx="22" cy="-2" r="4" fill="#0f172a" stroke="#38bdf8" stroke-width="2"/>' +
           '<rect class="twin-fill" x="-14" y="10" width="28" height="11" rx="2" fill="rgba(56,189,248,0.1)" stroke="#38bdf8" stroke-width="1.5"/>' +
           '<circle class="twin-wave" cx="0" cy="0" r="40" stroke="#ef4444" stroke-width="2"/>',
  motion: '<rect x="-24" y="-42" width="48" height="32" rx="8" fill="rgba(56,189,248,0.08)" stroke="rgba(255,255,255,0.32)" stroke-width="2"/>' +
          '<circle class="twin-fill" cx="0" cy="-26" r="10" fill="rgba(56,189,248,0.12)" stroke="#38bdf8" stroke-width="2"/>' +
          '<circle class="twin-dot" cx="14" cy="-35" r="2.5" fill="#10b981"/>' +
          '<path class="twin-stroke" d="M-15 2 Q0 12 15 2" stroke="#38bdf8" stroke-width="2.2" stroke-linecap="round"/>' +
          '<path class="twin-stroke" d="M-25 14 Q0 28 25 14" stroke="#38bdf8" stroke-width="2.2" stroke-linecap="round"/>' +
          '<path class="twin-stroke" d="M-36 27 Q0 45 36 27" stroke="#38bdf8" stroke-width="2.2" stroke-linecap="round"/>' +
          '<circle class="twin-wave" cx="0" cy="-4" r="44" stroke="#ef4444" stroke-width="2"/>',
  temp: '<rect x="-24" y="-48" width="48" height="96" rx="24" fill="rgba(56,189,248,0.05)" stroke="rgba(255,255,255,0.28)" stroke-width="1.8"/>' +
        '<rect x="-7" y="-36" width="14" height="52" rx="7" stroke="rgba(255,255,255,0.45)" stroke-width="2"/>' +
        '<circle class="twin-fill" cx="0" cy="24" r="14" fill="rgba(56,189,248,0.16)" stroke="#38bdf8" stroke-width="2.2"/>' +
        '<rect class="twin-dot" x="-3" y="-16" width="6" height="38" rx="3" fill="#38bdf8"/>' +
        '<line x1="11" y1="-24" x2="17" y2="-24" stroke="rgba(255,255,255,0.35)" stroke-width="1.5"/>' +
        '<line x1="11" y1="-12" x2="17" y2="-12" stroke="rgba(255,255,255,0.35)" stroke-width="1.5"/>' +
        '<line x1="11" y1="0" x2="17" y2="0" stroke="rgba(255,255,255,0.35)" stroke-width="1.5"/>' +
        '<circle class="twin-wave" cx="0" cy="0" r="42" stroke="#ef4444" stroke-width="2"/>',
  water: '<path class="twin-fill" d="M0 -42 C18 -16 30 0 30 16 A30 30 0 0 1 -30 16 C-30 0 -18 -16 0 -42 Z" fill="rgba(56,189,248,0.12)" stroke="#38bdf8" stroke-width="2.5" stroke-linejoin="round"/>' +
         '<path class="twin-stroke" d="M-14 14 A15 15 0 0 0 0 31" stroke="#38bdf8" stroke-width="2.2" stroke-linecap="round"/>' +
         '<circle class="twin-dot" cx="12" cy="18" r="3" fill="#10b981"/>' +
         '<circle class="twin-wave" cx="0" cy="8" r="40" stroke="#ef4444" stroke-width="2"/>'
};
function renderTwinIcon(id, sym) {
  var el = document.getElementById(id);
  if (!el) return;
  var key = TWIN_ICONS[sym] ? sym : 'door';
  if (el.dataset.sym === key) return;
  el.dataset.sym = key;
  el.innerHTML = TWIN_ICONS[key];
}
function isOpeningSym(sym) { return sym === 'door' || sym === 'window' || sym === 'gate'; }
function setArc(id, pct, color) {
  var el = document.getElementById(id);
  if (!el) return;
  var c = Math.max(0, Math.min(100, pct));
  el.style.strokeDashoffset = (157 - (157 * c / 100)).toFixed(1);
  if (color) el.style.stroke = color;
}
function renderTempUi(j) {
  var name = j.temp_name || 'Temperatur';
  var lblEl = document.getElementById('temp_kpi_lbl');
  if (lblEl) lblEl.innerText = name;
  var tileLbl = document.getElementById('temp_tile_lbl');
  if (tileLbl) tileLbl.innerText = name + ' (DS18B20)';
  var valEl = document.getElementById('g_temp_val');
  var stEl = document.getElementById('temp_kpi_state');
  var subEl = document.getElementById('temp_kpi_sub');
  var tileSt = document.getElementById('temp_tile_state');
  var ioLive = document.getElementById('io_temp_live');
  if (!j.temp_enabled) {
    setArc('g_temp_arc', 0, '#475569');
    if (valEl) valEl.innerText = '--';
    if (stEl) stEl.innerText = 'Deaktiviert';
    if (subEl) subEl.innerText = 'DS18B20 in I/O aktivieren';
    if (tileSt) tileSt.innerText = 'Deaktiviert';
    if (ioLive) ioLive.innerText = 'Deaktiviert';
    return;
  }
  var hasVal = !!j.temp_valid && j.temp_c !== null && j.temp_c !== undefined;
  var tempVal = hasVal ? Number(j.temp_c) : null;
  var st = j.temp_state || 'init';
  var col = (st === 'low_alarm' || st === 'high_alarm' || st === 'error')
    ? '#ef4444' : ((st === 'low_pending' || st === 'high_pending' || st === 'init') ? '#f59e0b' : '#10b981');
  var pct = hasVal ? Math.max(5, Math.min(100, Math.round((tempVal + 10) * 2))) : 10;
  setArc('g_temp_arc', pct, col);
  if (valEl) valEl.innerText = hasVal ? (tempVal.toFixed(1) + '°') : '--';
  var stateTxt = (hasVal ? (tempVal.toFixed(1) + ' °C · ') : '') + (j.temp_state_label || 'Warte...');
  var limParts = [];
  if (j.temp_low_enabled) limParts.push('Min ' + Number(j.temp_low_c).toFixed(1) + '°C');
  if (j.temp_high_enabled) limParts.push('Max ' + Number(j.temp_high_c).toFixed(1) + '°C');
  var limTxt = limParts.length ? limParts.join(' · ') : 'Nur Messung (GPIO ' + j.temp_pin + ')';
  if (stEl) stEl.innerText = stateTxt;
  if (subEl) subEl.innerText = limTxt;
  if (tileSt) tileSt.innerText = stateTxt + ' · GPIO ' + j.temp_pin;
  if (ioLive) ioLive.innerText = stateTxt;
}
function refreshTemperature(showPopup) {
  apiFetch('/temperature?refresh=1&t=' + Date.now())
    .then(r => { if (!r.ok) throw new Error('HTTP ' + r.status); return r.json(); })
    .then(j => {
      renderTempUi(j);
      if (showPopup) {
        var msg = !j.temp_enabled ? 'Temperatursensor (DS18B20) ist deaktiviert.' :
          ((j.temp_name || 'Temperatur') + ': ' +
           (j.temp_valid && j.temp_c !== null ? Number(j.temp_c).toFixed(1) + ' °C · ' : '') +
           (j.temp_state_label || ''));
        showToast(msg);
      }
    })
    .catch(e => { if (e && e.message !== '401' && showPopup) showModal('Temperaturabfrage fehlgeschlagen: ' + e); });
}
var statusLoading = false, mailPolling = false, statusFailCount = 0;
function updateStatus() {
  if (document.hidden || statusLoading || eventsLoading || camInFlight || mailPolling) return;
  statusLoading = true;
  apiFetch('/status?t=' + Date.now())
    .then(r => {
      if (!r.ok) throw new Error('HTTP ' + r.status);
      return r.json();
    })
    .then(j => {
      statusFailCount = 0;
      var lp = document.getElementById('live_pill');
      lp.classList.remove('offline');
      document.getElementById('live_txt').innerText = 'LIVE · ' + fmtUptime(j.uptime_s || 0);

      var txt = j.wifi_connected ? ('Verbunden mit ' + j.ssid + ' (' + j.ip + ')') : 'Nicht verbunden';
      if (j.wifi_connected) txt += ' [' + j.rssi + ' dBm]';
      if (j.wifi_tx_power) txt += ' · ' + j.wifi_tx_power + (j.wifi_power_save ? ' (Auto)' : ' (Fest)');
      document.getElementById('wifi_state').innerText = txt;
      document.getElementById('ap_state').innerText = j.ap_active ? 'Aktiv' : 'Abgeschaltet (WLAN aktiv)';

      var rssiPct = j.wifi_connected ? Math.max(5, Math.min(100, Math.round((j.rssi + 100) * 1.65))) : 0;
      setArc('g_wifi_arc', rssiPct, j.wifi_connected ? (j.rssi >= -60 ? '#10b981' : (j.rssi >= -72 ? '#f59e0b' : '#ef4444')) : '#475569');
      document.getElementById('g_rssi_val').innerText = j.wifi_connected ? (j.rssi + 'dB') : '--';
      document.getElementById('g_tx_badge').innerText = (j.wifi_tx_power || '--') + (j.wifi_power_save ? ' · Eco Auto' : ' · Fest');

      var freeKb = Math.round(j.heap_free / 1024), minKb = Math.round(j.heap_min / 1024);
      var heapPct = Math.max(5, Math.min(100, Math.round(j.heap_free * 100 / 260000)));
      setArc('g_heap_arc', heapPct, heapPct > 35 ? '#38bdf8' : '#f59e0b');
      document.getElementById('g_heap_pct').innerText = freeKb + 'K';
      document.getElementById('heap_state').innerText = freeKb + ' KB frei (Min: ' + minKb + ' KB)';

      var camTxt = j.camera_supported ? (j.camera_ready ? 'Bereit' : 'Nicht aktiv') : 'Nicht unterstützt';
      document.getElementById('cam_state').innerText = camTxt;
      var camBadge = document.getElementById('cam_nav_badge');
      if (camBadge) camBadge.classList.toggle('hidden', !!j.camera_supported);

      var ft = j.face_detect_enabled
        ? ('Aktiv (' + (j.face_detect_scans || 0) + ' Scans, ' + j.face_detect_hits + 'x' +
           (j.face_cooldown_active ? ', Abklingzeit)' : (j.face_detect_paused ? ', Pause)' : ')')))
        : 'Deaktiviert';
      document.getElementById('face_state').innerText = ft;
      if (document.getElementById('face_cam_state')) {
        document.getElementById('face_cam_state').innerText = ft +
          (j.face_detect_hits > 0 ? ' – letzte vor ' + j.face_last_ago_s + ' s (' + j.face_detect_last + ' Gesicht(er))' : '');
      }

      var fmt = (v) => (v === -1) ? 'Deaktiviert' : (v === 1 ? 'HIGH' : 'LOW');
      var n2 = j.in2_name || 'Eingang 2';
      var n3 = j.in3_name || 'Eingang 3';
      document.getElementById('io_in2_lbl').innerText = 'IN2 · ' + n2;
      document.getElementById('io_in3_lbl').innerText = 'IN3 · ' + n3;
      document.getElementById('twin_in2_hdr').innerText = 'IN2 · ' + n2;
      document.getElementById('twin_in3_hdr').innerText = 'IN3 · ' + n3;
      document.getElementById('twin_in2_svg').textContent = 'IN2 · ' + n2;
      document.getElementById('twin_in3_svg').textContent = 'IN3 · ' + n3;
      var in2ContactNc = !!j.in2_contact_nc;
      var in3ContactNc = !!j.in3_contact_nc;
      document.getElementById('twin_in2_contact_no').classList.toggle('hidden', in2ContactNc);
      document.getElementById('twin_in2_contact_nc').classList.toggle('hidden', !in2ContactNc);
      document.getElementById('twin_in2_contact_lbl').innerText = in2ContactNc ? 'Öffner' : 'Schließer';
      document.getElementById('twin_in3_contact_no').classList.toggle('hidden', in3ContactNc);
      document.getElementById('twin_in3_contact_nc').classList.toggle('hidden', !in3ContactNc);
      document.getElementById('twin_in3_contact_lbl').innerText = in3ContactNc ? 'Öffner' : 'Schließer';
      document.getElementById('io_set_state').innerText = fmt(j.io_set) + (j.io_set >= 0 ? (j.io_set_active ? ' (Aktiv)' : ' (Ruhe)') : '');
      document.getElementById('io_in3_state').innerText = fmt(j.io_in3) + (j.io_in3 >= 0 ? (j.io_in3_active ? ' (Aktiv)' : ' (Ruhe)') : '');
      document.getElementById('io_reset_state').innerText = fmt(j.io_reset) + (j.io_reset >= 0 ? (j.io_reset_active ? ' (Aktiv)' : ' (Ruhe)') : '');
      var outTxt = fmt(j.io_out) + (j.io_out_active ? ' (EIN)' : (j.io_out >= 0 ? ' (AUS)' : ''));
      document.getElementById('io_out_state').innerText = outTxt;
      if (document.getElementById('io_tab_out_state')) document.getElementById('io_tab_out_state').innerText = outTxt;

      // Animate Digital Twin
      var in2Sym = j.in2_symbol || 'door';
      var in3Sym = j.in3_symbol || 'window';
      renderTwinIcon('twin_in2_slot', in2Sym);
      renderTwinIcon('twin_in3_slot', in3Sym);
      var stg = document.getElementById('twin_stage');
      var hdrLogo = document.getElementById('hdr_logo');
      var secBan = document.getElementById('sec_banner');
      var doorOpen = !!j.io_set_active;
      var winOpen = !!j.io_in3_active;
      var outOn = !!j.io_out_active;
      var tempAlarm = !!j.temp_enabled && (j.temp_state === 'low_alarm' || j.temp_state === 'high_alarm');
      var anyAlarm = doorOpen || winOpen || outOn || tempAlarm;
      stg.classList.toggle('in2-open', doorOpen);
      stg.classList.toggle('in3-open', winOpen);
      stg.classList.toggle('out-on', outOn);
      hdrLogo.classList.toggle('alarm', anyAlarm);
      secBan.classList.toggle('alarm', anyAlarm);
      secBan.innerText = anyAlarm ? 'ALARM · KONTAKT / TEMPERATUR / AUSGANG AKTIV' : 'SYSTEM GESICHERT · ALLE KONTAKTE RUHIG';
      renderTempUi(j);

      var in2ActiveTxt = isOpeningSym(in2Sym) ? 'Offen / Ausgelöst' : 'Aktiv / Ausgelöst';
      var in2IdleTxt = isOpeningSym(in2Sym) ? 'Geschlossen' : 'Ruhe';
      var in3ActiveTxt = isOpeningSym(in3Sym) ? 'Offen / Ausgelöst' : 'Aktiv / Ausgelöst';
      var in3IdleTxt = isOpeningSym(in3Sym) ? 'Geschlossen' : 'Ruhe';
      document.getElementById('twin_door_lbl').innerHTML =
        '<i class="sdot ' + (j.io_set === -1 ? '' : (doorOpen ? 'err' : 'ok')) + '"></i>' +
        (j.io_set === -1 ? 'Deaktiviert' : (doorOpen ? in2ActiveTxt : in2IdleTxt));
      document.getElementById('twin_win_lbl').innerHTML =
        '<i class="sdot ' + (j.io_in3 === -1 ? '' : (winOpen ? 'err' : 'ok')) + '"></i>' +
        (j.io_in3 === -1 ? 'Deaktiviert' : (winOpen ? in3ActiveTxt : in3IdleTxt));

      document.getElementById('mail_queue_state').innerText =
        j.mail_pending + ' ausstehend · ' + j.mail_failed + ' fehlgeschlagen · ' +
        j.mail_rejected + ' abgelehnt' + (j.mail_error ? ' (' + j.mail_error + ')' : '');
      document.getElementById('history_ntfy_state').innerText = j.history_ntfy_enabled
        ? (j.history_ntfy_pending + ' ausstehend · ' + j.history_ntfy_failed + ' fehlgeschlagen' +
           (j.history_ntfy_error ? ' (' + j.history_ntfy_error + ')' : ''))
        : 'Deaktiviert';
      document.getElementById('history_telegram_state').innerText = j.history_telegram_enabled
        ? (j.history_telegram_pending + ' ausstehend · ' + j.history_telegram_failed + ' fehlgeschlagen' +
           (j.history_telegram_error ? ' (' + j.history_telegram_error + ')' : ''))
        : 'Deaktiviert';
      var ts = j.time_valid
        ? ((j.time_str || '') + ' (' + (j.time_source || 'OK') + ')')
        : ('Nicht gestellt (Laufzeit ' + fmtUptime(j.uptime_s || 0) + ')');
      var sysTimeEl = document.getElementById('sys_time_state');
      if (sysTimeEl) sysTimeEl.innerText = ts;
      var clkEl = document.getElementById('clock_now_lbl');
      if (clkEl) clkEl.innerText = ts;
    })
    .catch(e => {
      if (e && e.message === '401') return;
      if (++statusFailCount >= 2) {
        document.getElementById('live_pill').classList.add('offline');
        document.getElementById('live_txt').innerText = 'VERBINDUNG...';
        document.getElementById('wifi_state').innerText = 'Verbindung zum ESP unterbrochen (evtl. Kanalwechsel)...';
      }
    })
    .finally(() => { statusLoading = false; });
}
setInterval(updateStatus, 3000);
document.addEventListener('DOMContentLoaded', updateStatus);

function scanWifi() {
  var l = document.getElementById('wifi_list');
  l.innerHTML = '<div style="padding:12px;color:#94a3b8;">Suche WLAN-Netzwerke...</div>';
  apiFetch('/scan?start=1&t=' + Date.now())
    .then(() => setTimeout(checkScan, 3500))
    .catch(e => { if (e && e.message !== '401') l.innerHTML = '<div style="padding:12px;">Fehler beim Starten</div>'; });
}
function checkScan() {
  var l = document.getElementById('wifi_list');
  apiFetch('/scan?t=' + Date.now())
    .then(r => { if (r.status === 202) { setTimeout(checkScan, 1000); return null; } return r.json(); })
    .then(data => {
      if (!data) return;
      l.innerHTML = '';
      if (data.length === 0) { l.innerHTML = '<div style="padding:12px;">Keine Netzwerke gefunden</div>'; return; }
      var hdr = document.createElement('div');
      hdr.className = 'wf-row';
      hdr.style.background = 'rgba(255,255,255,0.05)';
      hdr.innerHTML = '<b>Gefundene Netze (' + data.length + ')</b><span style="font-weight:700;">&#10005;</span>';
      hdr.onclick = function() { l.innerHTML = ''; };
      l.appendChild(hdr);
      data.sort((a, b) => b.rssi - a.rssi).forEach(e => {
        var d = document.createElement('div'); d.className = 'wf-row';
        var left = document.createElement('b'); left.textContent = e.ssid || '(versteckt)';
        var right = document.createElement('span'); right.style.display = 'inline-flex'; right.style.alignItems = 'center';
        var lvl = e.rssi >= -55 ? 4 : (e.rssi >= -67 ? 3 : (e.rssi >= -78 ? 2 : 1));
        var bars = document.createElement('span'); bars.className = 'wf-bars';
        for (var i = 1; i <= 4; ++i) {
          var bar = document.createElement('i'); bar.style.height = (3 + i * 2.5) + 'px';
          if (i <= lvl) bar.className = 'on';
          bars.appendChild(bar);
        }
        var dbm = document.createElement('span'); dbm.style.color = '#94a3b8'; dbm.style.fontSize = '0.84rem';
        dbm.textContent = e.rssi + ' dBm';
        right.appendChild(bars); right.appendChild(dbm);
        d.appendChild(left); d.appendChild(right);
        d.onclick = function() { document.getElementById('ssid').value = e.ssid; showToast('SSID "' + e.ssid + '" übernommen'); };
        l.appendChild(d);
      });
    })
    .catch(() => { l.innerHTML = '<div style="padding:12px;">Fehler beim Abrufen</div>'; });
}
function showToast(msg) {
  var t = document.getElementById('toast');
  t.innerText = msg; t.classList.add('show');
  setTimeout(() => t.classList.remove('show'), 2600);
}
function showModal(msg) {
  document.getElementById('modal-msg').innerText = msg;
  document.getElementById('modal-buttons').innerHTML = '<button onclick="hideModal()">OK</button>';
  document.getElementById('modal').style.display = 'flex';
}
function hideModal() { document.getElementById('modal').style.display = 'none'; }
document.addEventListener('keydown', e => { if (e.key === 'Escape') hideModal(); });
function showConfirm(msg, onConfirm) {
  document.getElementById('modal-msg').innerText = msg;
  var buttons = document.getElementById('modal-buttons');
  buttons.innerHTML = '<button id="confirm-ok">OK</button><button onclick="hideModal()" style="background:#334155">Abbrechen</button>';
  document.getElementById('confirm-ok').onclick = function() { hideModal(); onConfirm(); };
  document.getElementById('modal').style.display = 'flex';
}
function resetOutput() {
  showConfirm('Ausgang wirklich auf den Initialzustand zurücksetzen?', () => {
    apiFetch('/output-reset', { method: 'POST' })
      .then(r => r.text().then(txt => { if (!r.ok) throw new Error(txt || r.statusText); showToast(txt); updateStatus(); }))
      .catch(e => { if (e && e.message !== '401') showModal('Fehler beim Rücksetzen: ' + e); });
  });
}
function testOutput(mode) {
  apiFetch('/output-test', { method: 'POST', body: new URLSearchParams({ mode: mode || 'pulse' }) })
    .then(r => r.text().then(txt => { if (!r.ok) throw new Error(txt || r.statusText); showToast(txt); updateStatus(); }))
    .catch(e => { if (e && e.message !== '401') showModal(e.message || String(e)); });
}
function pad2(n) { return (n < 10 ? '0' : '') + n; }
function fillBrowserDateTime() {
  var inp = document.getElementById('manual_dt');
  if (!inp || inp.value) return;
  var d = new Date();
  inp.value = d.getFullYear() + '-' + pad2(d.getMonth() + 1) + '-' + pad2(d.getDate()) +
    'T' + pad2(d.getHours()) + ':' + pad2(d.getMinutes()) + ':' + pad2(d.getSeconds());
}
function syncBrowserTime() {
  var ep = Math.floor(Date.now() / 1000);
  apiFetch('/set-time', { method: 'POST', body: new URLSearchParams({ epoch: String(ep) }) })
    .then(r => r.text().then(txt => ({ ok: r.ok, txt: txt })))
    .then(res => {
      if (res.ok) { showToast(res.txt); updateStatus(); }
      else showModal(res.txt || 'Fehler beim Setzen der Uhrzeit');
    })
    .catch(e => { if (e && e.message !== '401') showModal('Fehler: ' + e); });
}
function applyTzPreset(sel) {
  if (sel && sel.value) {
    var inp = document.getElementById('tz_input');
    if (inp) inp.value = sel.value;
  }
}
function syncTzPreset() {
  var inp = document.getElementById('tz_input'), sel = document.getElementById('tz_preset');
  if (!inp || !sel) return;
  var val = inp.value.trim(), matched = '';
  for (var i = 0; i < sel.options.length; ++i) {
    if (sel.options[i].value === val) { matched = val; break; }
  }
  sel.value = matched;
}
function setTestButtonsDisabled(disabled, activeBtn, activeText) {
  document.querySelectorAll('[data-test-ch]').forEach(b => {
    if (!b.dataset.orig) b.dataset.orig = b.innerText;
    b.disabled = disabled;
    b.innerText = (disabled && b === activeBtn) ? activeText : b.dataset.orig;
  });
}
function pollMailStatus(activeBtn) {
  mailPolling = true;
  setTimeout(() => {
    apiFetch('/mail_status')
      .then(r => r.text())
      .then(txt => {
        if (txt === 'RUNNING') pollMailStatus(activeBtn);
        else { mailPolling = false; showModal(txt); setTestButtonsDisabled(false, activeBtn, ''); }
      })
      .catch(e => { mailPolling = false; if (!e || e.message !== '401') showModal('Status-Fehler: ' + e); setTestButtonsDisabled(false, activeBtn, ''); });
  }, 2500);
}
function sendTest(channel, btn) {
  setTestButtonsDisabled(true, btn, 'Sende...');
  var imgMode = document.getElementById('test_image_mode').value;
  var body = new URLSearchParams({ channel: channel, image_mode: imgMode });
  apiFetch('/send', { method: 'POST', body: body })
    .then(r => { if (r.ok) pollMailStatus(btn); else r.text().then(txt => { showModal(txt); setTestButtonsDisabled(false, btn, ''); }); })
    .catch(e => { if (!e || e.message !== '401') showModal('Fehler: ' + e); setTestButtonsDisabled(false, btn, ''); });
}
function uploadOta() {
  var inp = document.getElementById('ota_file'), st = document.getElementById('ota_status'),
      bar = document.getElementById('ota_bar'), btn = document.getElementById('btn_ota');
  if (!inp || !inp.files || inp.files.length === 0) { showModal('Bitte zuerst eine firmware.bin-Datei auswählen.'); return; }
  var file = inp.files[0];
  showConfirm('Firmware "' + file.name + '" (' + Math.round(file.size / 1024) + ' KB) jetzt flashen? Das Gerät startet danach neu.', () => {
    btn.disabled = true; st.innerText = '0 %'; if (bar) bar.style.width = '0%';
    var xhr = new XMLHttpRequest();
    xhr.open('POST', '/ota', true);
    xhr.upload.onprogress = function(ev) {
      if (ev.lengthComputable) {
        var pct = Math.round(ev.loaded * 100 / ev.total);
        st.innerText = pct + ' %';
        if (bar) bar.style.width = pct + '%';
      }
    };
    xhr.onload = function() {
      btn.disabled = false;
      if (xhr.status === 200) {
        st.innerText = 'Fertig – Neustart...';
        showModal('Firmware erfolgreich aktualisiert. Das Gerät startet jetzt neu.');
        setTimeout(() => { location.href = '/'; }, 10000);
      } else { st.innerText = 'Fehler'; showModal('OTA fehlgeschlagen: ' + (xhr.responseText || xhr.statusText)); }
    };
    xhr.onerror = function() { btn.disabled = false; st.innerText = 'Verbindungsfehler'; showModal('OTA-Upload abgebrochen oder Verbindung verloren.'); };
    xhr.send(file);
  });
}
document.addEventListener('DOMContentLoaded', () => {
  renderTwinIcon('twin_in2_slot', '%IN2_SYMBOL%');
  renderTwinIcon('twin_in3_slot', '%IN3_SYMBOL%');
  fillBrowserDateTime();
  syncTzPreset();
  document.querySelectorAll('form').forEach(f => {
    f.onsubmit = (e) => {
      e.preventDefault();
      var b = f.querySelector('button[type="submit"]'), t = b.innerText;
      b.innerText = 'Speichere...'; b.disabled = true;
      var fd = new FormData(f);
      apiFetch(f.action, { method:'POST', body:new URLSearchParams(fd) })
        .then(r => r.text().then(txt => ({ ok: r.ok, txt: txt })))
        .then(res => {
          if (res.ok && fd.has('gui_name')) {
            var newName = (fd.get('gui_name') || '').trim();
            if (newName) {
              document.title = newName;
              var el = document.getElementById('app_title');
              if (el) el.textContent = newName;
            }
          }
          if (res.ok && (res.txt === 'OK' || f.getAttribute('action') === '/set-time')) {
            showToast(res.txt === 'OK' ? 'Einstellungen erfolgreich gespeichert' : res.txt);
            updateStatus();
            if (fd.has('camera_config') && camTabActive()) setTimeout(loadCamSnapshot, 250);
          }
          else showModal(res.txt === 'OK' ? 'Einstellungen erfolgreich gespeichert.' : res.txt);
        })
        .catch(e => { if (!e || e.message !== '401') showModal('Fehler: ' + e); })
        .finally(() => { b.innerText = t; b.disabled = false; });
    };
  });
});
</script>
</head>
<body>
<header>
  <div class="hdr-left">
    <div class="logo" id="hdr_logo"><svg viewBox="0 0 32 24" width="32" height="24" fill="none" stroke="#fff" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><rect x="3" y="3" width="10" height="18" rx="1"/><circle cx="10.5" cy="12" r="1" fill="#fff" stroke="none"/><line x1="1" y1="21" x2="15" y2="21"/><rect x="18" y="5" width="11" height="11" rx="1"/><line x1="23.5" y1="5" x2="23.5" y2="16"/><line x1="18" y1="10.5" x2="29" y2="10.5"/><line x1="16.5" y1="18" x2="30.5" y2="18"/></svg></div>
    <div class="title-wrap">
      <div class="title" id="app_title">%GUI_NAME%</div>
      <div class="hdr-sub"><span>%HOSTNAME%</span><span class="live-pill" id="live_pill"><i class="dot"></i><span id="live_txt">VERBINDE...</span></span></div>
    </div>
  </div>
  <div class="hdr-right">
    <div class="th-dots" title="Farbthema wählen">
      <button type="button" class="th-dot" style="background:#e11d48" onclick="setTheme('')" aria-label="Rot"></button>
      <button type="button" class="th-dot" style="background:#0ea5e9" onclick="setTheme('cyan')" aria-label="Cyan"></button>
      <button type="button" class="th-dot" style="background:#10b981" onclick="setTheme('emerald')" aria-label="Smaragd"></button>
      <button type="button" class="th-dot" style="background:#f59e0b" onclick="setTheme('amber')" aria-label="Bernstein"></button>
    </div>
  </div>
</header>
<nav>
  <button id="btn_status" class="active" onclick="showTab('status')"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><path d="M3 12h4l3-9 4 18 3-9h4"/></svg>Status</button>
  <button id="btn_camera" onclick="showTab('camera')"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><path d="M23 19a2 2 0 0 1-2 2H3a2 2 0 0 1-2-2V8a2 2 0 0 1 2-2h4l2-3h6l2 3h4a2 2 0 0 1 2 2z"/><circle cx="12" cy="13" r="4"/></svg>Kamera<span class="nav-badge hidden" id="cam_nav_badge">N/A</span></button>
  <button id="btn_history" onclick="showTab('history')"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><circle cx="12" cy="12" r="10"/><polyline points="12 6 12 12 16 14"/></svg>Verlauf</button>
  <button id="btn_wifi" onclick="showTab('wifi')"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><path d="M5 12.55a11 11 0 0 1 14.08 0"/><path d="M8.53 16.11a6 6 0 0 1 6.95 0"/><line x1="12" y1="20" x2="12.01" y2="20"/></svg>WLAN</button>
  <button id="btn_smtp" onclick="showTab('smtp')"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><rect x="2" y="4" width="20" height="16" rx="2"/><polyline points="22,6 12,13 2,6"/></svg>SMTP</button>
  <button id="btn_ntfy" onclick="showTab('ntfy')"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><path d="M18 8A6 6 0 0 0 6 8c0 7-3 9-3 9h18s-3-2-3-9"/><path d="M13.73 21a2 2 0 0 1-3.46 0"/></svg>ntfy</button>
  <button id="btn_telegram" onclick="showTab('telegram')"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><line x1="22" y1="2" x2="11" y2="13"/><polygon points="22 2 15 22 11 13 2 9 22 2"/></svg>Telegram</button>
  <button id="btn_login" onclick="showTab('login')"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><rect x="3" y="11" width="18" height="11" rx="2"/><path d="M7 11V7a5 5 0 0 1 10 0v4"/></svg>Login</button>
  <button id="btn_io" onclick="showTab('io')"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><rect x="4" y="4" width="16" height="16" rx="2"/><line x1="9" y1="9" x2="15" y2="9"/><line x1="9" y1="15" x2="15" y2="15"/></svg>I/O</button>
  <button id="btn_test" onclick="showTab('test')"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><polygon points="13 2 3 14 12 14 11 22 21 10 12 10 13 2"/></svg>Test</button>
  <button id="btn_about" onclick="showTab('about')"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><circle cx="12" cy="12" r="10"/><line x1="12" y1="16" x2="12" y2="12"/><line x1="12" y1="8" x2="12.01" y2="8"/></svg>Über</button>
  <button id="btn_output_reset" class="nav-sep" onclick="resetOutput()">Rücksetzen</button>
  <button id="btn_restart" class="nav-danger" onclick="showConfirm('Wirklich neu starten?', () => { showModal('System wird neu gestartet...'); location.href='/restart'; })">Neustart</button>
  <button id="btn_logout" onclick="location.href='/logout'">Logout</button>
</nav>
<div class="container">

  <div class="tab" id="status">
    <div class="twin-hero">
      <div class="twin-stage" id="twin_stage">
        <svg class="twin-svg" viewBox="0 0 320 170" fill="none" xmlns="http://www.w3.org/2000/svg" aria-label="Live-Kontakt-Visualisierung">
          <rect x="14" y="14" width="292" height="142" rx="12" fill="rgba(15,23,42,0.55)" stroke="rgba(255,255,255,0.12)" stroke-width="1.5"/>
          <line x1="28" y1="142" x2="292" y2="142" stroke="rgba(255,255,255,0.22)" stroke-width="2" stroke-linecap="round"/>
          <!-- Configurable IN2 Symbol -->
          <g id="twin_in2_slot" transform="translate(77,86)"></g>
          <text id="twin_in2_svg" x="77" y="154" fill="#94a3b8" font-size="10" text-anchor="middle" font-family="sans-serif">IN2 · %IN2_NAME%</text>
          <!-- Center Telemetry Beacon (OUT) -->
          <line x1="116" y1="54" x2="152" y2="54" stroke="rgba(255,255,255,0.15)" stroke-width="1.5" stroke-dasharray="3 3"/>
          <line x1="168" y1="54" x2="194" y2="54" stroke="rgba(255,255,255,0.15)" stroke-width="1.5" stroke-dasharray="3 3"/>
          <circle cx="160" cy="54" r="16" fill="rgba(255,255,255,0.04)" stroke="rgba(255,255,255,0.18)" stroke-width="1.5"/>
          <circle class="twin-beacon" cx="160" cy="54" r="7"/>
          <circle class="twin-wave" cx="160" cy="54" r="22" stroke="#ef4444" stroke-width="1.5"/>
          <text x="160" y="84" fill="#94a3b8" font-size="9" text-anchor="middle" font-family="sans-serif">ALARM</text>
          <!-- Configurable IN3 Symbol -->
          <g id="twin_in3_slot" transform="translate(240,86)"></g>
          <text id="twin_in3_svg" x="240" y="154" fill="#94a3b8" font-size="10" text-anchor="middle" font-family="sans-serif">IN3 · %IN3_NAME%</text>
        </svg>
      </div>
      <div class="twin-info">
        <div class="sec-banner" id="sec_banner">SYSTEM INITIALISIERT...</div>
        <div class="twin-pills">
          <div class="tpill">
            <small id="twin_in2_hdr">IN2 · %IN2_NAME%</small>
            <strong id="twin_door_lbl"><i class="sdot"></i>Lade...</strong>
            <div class="contact-type">
              <svg class="contact-diagram" viewBox="0 0 52 24" aria-hidden="true">
                <g id="twin_in2_contact_no" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
                  <path d="M1 12h13m0 0 17-8m3 8h17"/><circle cx="14" cy="12" r="1.5" fill="currentColor"/><circle cx="34" cy="12" r="1.5" fill="currentColor"/>
                </g>
                <g id="twin_in2_contact_nc" class="hidden" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
                  <path d="M1 12h13m0 0h20m3 0h14"/><circle cx="14" cy="12" r="1.5" fill="currentColor"/><circle cx="34" cy="12" r="1.5" fill="currentColor"/>
                </g>
              </svg>
              <span id="twin_in2_contact_lbl">Schließer</span>
            </div>
          </div>
          <div class="tpill">
            <small id="twin_in3_hdr">IN3 · %IN3_NAME%</small>
            <strong id="twin_win_lbl"><i class="sdot"></i>Lade...</strong>
            <div class="contact-type">
              <svg class="contact-diagram" viewBox="0 0 52 24" aria-hidden="true">
                <g id="twin_in3_contact_no" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
                  <path d="M1 12h13m0 0 17-8m3 8h17"/><circle cx="14" cy="12" r="1.5" fill="currentColor"/><circle cx="34" cy="12" r="1.5" fill="currentColor"/>
                </g>
                <g id="twin_in3_contact_nc" class="hidden" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
                  <path d="M1 12h13m0 0h20m3 0h14"/><circle cx="14" cy="12" r="1.5" fill="currentColor"/><circle cx="34" cy="12" r="1.5" fill="currentColor"/>
                </g>
              </svg>
              <span id="twin_in3_contact_lbl">Schließer</span>
            </div>
          </div>
        </div>
        <div class="cam-bar" style="margin-top:4px;">
          <button type="button" class="action btn-sec" onclick="resetOutput()">Ausgang rücksetzen</button>
          <button type="button" class="action" onclick="showTab('test')">Kanäle testen</button>
        </div>
      </div>
    </div>

    <div class="kpi-grid">
      <div class="kpi">
        <div class="gauge">
          <svg viewBox="0 0 60 60"><circle class="gauge-bg" cx="30" cy="30" r="25"/><circle class="gauge-val" id="g_wifi_arc" cx="30" cy="30" r="25"/></svg>
          <div class="gauge-txt" id="g_rssi_val">--</div>
        </div>
        <div class="kpi-body">
          <div class="kpi-lbl">WLAN &amp; Energie</div>
          <div class="kpi-main" id="wifi_state">Lade...</div>
          <div class="kpi-sub">AP: <span id="ap_state">...</span></div>
          <div class="eco-chip" id="g_tx_badge">--</div>
        </div>
      </div>
      <div class="kpi">
        <div class="gauge">
          <svg viewBox="0 0 60 60"><circle class="gauge-bg" cx="30" cy="30" r="25"/><circle class="gauge-val" id="g_heap_arc" cx="30" cy="30" r="25"/></svg>
          <div class="gauge-txt" id="g_heap_pct">--</div>
        </div>
        <div class="kpi-body">
          <div class="kpi-lbl">Arbeitsspeicher</div>
          <div class="kpi-main" id="heap_state">...</div>
          <div class="kpi-sub">Echtzeit-Telemetrie</div>
        </div>
      </div>
      <div class="kpi">
        <div class="gauge">
          <svg viewBox="0 0 60 60"><circle class="gauge-bg" cx="30" cy="30" r="25"/><circle class="gauge-val" cx="30" cy="30" r="25" style="stroke-dashoffset:40;stroke:#a855f7"/></svg>
          <div class="gauge-txt">CAM</div>
        </div>
        <div class="kpi-body">
          <div class="kpi-lbl">Kamera &amp; KI</div>
          <div class="kpi-main" id="cam_state">...</div>
          <div class="kpi-sub" id="face_state">...</div>
        </div>
      </div>
      <div class="kpi">
        <div class="gauge">
          <svg viewBox="0 0 60 60"><circle class="gauge-bg" cx="30" cy="30" r="25"/><circle class="gauge-val" id="g_temp_arc" cx="30" cy="30" r="25"/></svg>
          <div class="gauge-txt" id="g_temp_val">--</div>
        </div>
        <div class="kpi-body">
          <div class="kpi-lbl" id="temp_kpi_lbl">Temperatur</div>
          <div class="kpi-main" id="temp_kpi_state">...</div>
          <div class="kpi-sub" id="temp_kpi_sub">DS18B20</div>
          <button type="button" class="action btn-sec" style="margin-top:6px;padding:4px 9px;font-size:0.75rem;" onclick="refreshTemperature(true)">Abfragen</button>
        </div>
      </div>
    </div>

    <div class="card">
      <h2>I/O &amp; Benachrichtigungskanäle</h2>
      <div class="matrix">
        <div class="m-tile"><b>IN1 · Rücksetzen</b><span id="io_reset_state">...</span></div>
        <div class="m-tile"><b id="io_in2_lbl">IN2 · %IN2_NAME%</b><span id="io_set_state">...</span></div>
        <div class="m-tile"><b id="io_in3_lbl">IN3 · %IN3_NAME%</b><span id="io_in3_state">...</span></div>
        <div class="m-tile"><b>Alarmausgang (IN5)</b><span id="io_out_state">...</span></div>
        <div class="m-tile"><b>Alarm-Warteschlange</b><span id="mail_queue_state">...</span></div>
        <div class="m-tile"><b>Verlauf &rarr; ntfy</b><span id="history_ntfy_state">...</span></div>
        <div class="m-tile"><b>Verlauf &rarr; Telegram</b><span id="history_telegram_state">...</span></div>
        <div class="m-tile"><b id="temp_tile_lbl">Temperatur (DS18B20)</b><span id="temp_tile_state">...</span></div>
        <div class="m-tile"><b>Systemzeit</b><span id="sys_time_state">...</span></div>
      </div>
    </div>
  </div>

  <div class="card tab hidden" id="camera">
    <h2>Kamera-Vorschau &amp; Personenerkennung</h2>
    <p>Status: <strong id="cam_status" style="color:var(--text);">Wird geladen...</strong></p>
    <div class="cam-bar">
      <button type="button" class="action" id="btn_cam_live" onclick="toggleCamLive()">Live-Vorschau pausieren</button>
      <button type="button" class="action btn-sec" onclick="loadCamSnapshot()">Foto aktualisieren</button>
    </div>
    <div class="cam-wrap"><img id="cam_img" alt="Kamera-Vorschau"></div>
    <hr style="border:0; border-top:1px solid var(--border); margin:20px 0;">
    <h3>Personenerkennung (Kamera-Trigger)</h3>
    <p class="hint">Erkennt Personen im Kamerabild und löst automatisch die gewählten Kanäle aus. Erkennungsstatus: <strong id="face_cam_state" style="color:var(--text);">...</strong></p>
    <form action="/save" method="POST">
      <input type="hidden" name="camera_config" value="1">
      <label>Bilddrehung (Ausrichtung)</label>
      <select name="camera_rotation">
        <option value="0" %CAMERA_ROT_0%>0° (Normal / Querformat)</option>
        <option value="90" %CAMERA_ROT_90%>90° im Uhrzeigersinn (Hochkant rechts)</option>
        <option value="180" %CAMERA_ROT_180%>180° (kopfüber)</option>
        <option value="270" %CAMERA_ROT_270%>270° / 90° gegen Uhrzeigersinn (Hochkant links)</option>
      </select>
      <label class="sw"><input type="checkbox" name="camera_vflip" %CAMERA_VFLIP%><span class="sl"></span><span>Bild vertikal spiegeln (oben / unten)</span></label>
      <label class="sw"><input type="checkbox" name="camera_hmirror" %CAMERA_HMIRROR%><span class="sl"></span><span>Bild horizontal spiegeln (links / rechts)</span></label>
      <label class="sw"><input type="checkbox" name="face_detect_enabled" %FACE_DETECT_ENABLED%><span class="sl"></span><span>Personenerkennung aktivieren</span></label>
      <label class="sw"><input type="checkbox" name="face_detect_confirm2" %FACE_DETECT_CONFIRM2%><span class="sl"></span><span>2-Frame-Bestätigung (weniger Fehlalarme)</span></label>
      <label>Auslösekanäle bei Personenerkennung</label>
      <label class="sw"><input type="checkbox" name="face_ch_mail" %FACE_CH_MAIL%><span class="sl"></span><span>E-Mail (SMTP)</span></label>
      <label class="sw"><input type="checkbox" name="face_ch_ntfy" %FACE_CH_NTFY%><span class="sl"></span><span>ntfy Push</span></label>
      <label class="sw"><input type="checkbox" name="face_ch_telegram" %FACE_CH_TELEGRAM%><span class="sl"></span><span>Telegram</span></label>
      <label>Abklingzeit zwischen Auslösungen (Sekunden, 5–3600)</label>
      <input type="number" name="face_detect_cooldown_s" min="5" max="3600" value="%FACE_DETECT_COOLDOWN%">
      <button type="submit" class="action">Speichern</button>
    </form>
  </div>

  <div class="card tab hidden" id="history">
    <h2>Ereignisverlauf</h2>
    <div class="ev-bar">
      <select id="ev_filter" onchange="loadEvents()">
        <option value="">Alle Ereignisse</option>
        <option value="Fehler">Nur Fehler</option>
        <option value="Kamera">Kamera</option>
        <option value="Mail">Mail</option>
        <option value="ntfy">ntfy</option>
        <option value="Telegram">Telegram</option>
        <option value="Trigger">Trigger</option>
        <option value="Ausgang">Ausgang</option>
        <option value="System">System</option>
        <option value="WLAN">WLAN</option>
        <option value="Web">Web</option>
      </select>
      <input type="search" id="ev_search" placeholder="Verlauf durchsuchen..." oninput="loadEvents()">
      <button type="button" class="action" onclick="loadEvents()">Aktualisieren</button>
    </div>
    <div class="ev-wrap">
      <table id="ev_table">
        <thead><tr><th>Zeit</th><th>Bereich</th><th>Ereignis</th></tr></thead>
        <tbody id="ev_body"></tbody>
      </table>
    </div>
    <p id="ev_info" style="font-size:0.85rem;"></p>
    <p style="font-size:0.82rem;">Ringspeicher mit den letzten 64 Ereignissen im RAM (flüchtig bei Neustart).</p>
  </div>

  <div class="card tab hidden" id="wifi">
    <h2>WLAN &amp; Gerät</h2>
    <form method="POST" action="/save">
      <input type="hidden" name="wifi_config" value="1">
      <label>Anzeigename (GUI-Titel)</label>
      <input type="text" name="gui_name" value="%GUI_NAME%" maxlength="64" required>
      <label>Gerätename (Hostname / AP-SSID)</label>
      <input type="text" name="hostname" value="%HOSTNAME%" maxlength="32">
      <label>WLAN-SSID</label>
      <div style="display:flex; gap:8px; align-items:flex-end;">
        <input type="text" id="ssid" name="wifi_ssid" value="%WIFI_SSID%" style="flex:1; min-width:0;">
        <button type="button" class="action btn-sec" onclick="scanWifi()" style="margin-top:6px; width:auto; padding:11px 16px;">Netzwerke suchen</button>
      </div>
      <div id="wifi_list"></div>
      <label>WLAN-Passwort (Router)</label>
      <input type="password" name="wifi_pass" autocomplete="new-password" placeholder="Leer lassen = unverändert">
      <label>Access-Point-Passwort des Geräts</label>
      <input type="password" name="ap_pass" autocomplete="new-password" minlength="8" maxlength="63" placeholder="Leer lassen = unverändert">
      <label class="sw"><input type="checkbox" name="wifi_power_save" %WIFI_POWER_SAVE%><span class="sl"></span><span>WLAN-Sendeleistung bei starkem Signal automatisch reduzieren (Stromsparmodus)</span></label>
      <label class="sw"><input type="checkbox" name="ap_disable_on_wifi" %AP_DISABLE_ON_WIFI%><span class="sl"></span><span>Access Point abschalten, sobald WLAN verbunden ist (reaktiviert sich bei Verlust)</span></label>
      <p>AP-Passwort: 8 bis 63 Bytes. Änderungen am AP-Passwort werden nach einem Neustart wirksam.</p>
      <button class="action" type="submit">Speichern</button>
    </form>
    <hr style="border:0; border-top:1px solid var(--border); margin:22px 0;">
    <h3>Datum, Uhrzeit &amp; Zeitzone</h3>
    <p>Aktuelle Gerätezeit: <strong id="clock_now_lbl" style="color:var(--text);">...</strong></p>
    <form action="/set-time" method="POST">
      <label>Uhrzeit manuell einstellen (Datum &amp; Uhrzeit)</label>
      <input type="datetime-local" id="manual_dt" name="datetime" step="1" required>
      <div class="btn-row">
        <button class="action" type="submit">Uhrzeit setzen</button>
        <button class="action btn-sec" type="button" onclick="syncBrowserTime()">Browser-Zeit übernehmen</button>
      </div>
    </form>
    <form action="/save" method="POST" style="margin-top:18px;">
      <input type="hidden" name="time_config" value="1">
      <label class="sw"><input type="checkbox" name="ntp_enabled" %NTP_ENABLED%><span class="sl"></span><span>Automatische Zeitsynchronisation über NTP aktivieren</span></label>
      <label>NTP-Server</label>
      <input type="text" name="ntp_server" value="%NTP_SERVER%" maxlength="64" placeholder="pool.ntp.org">
      <label>Zeitzone (UTC+ / UTC- oder Region)</label>
      <select id="tz_preset" onchange="applyTzPreset(this)">
        <option value="">-- Benutzerdefiniert (POSIX-TZ unten) --</option>
        <option value="CET-1CEST,M3.5.0,M10.5.0/3">Mitteleuropa / Berlin / Wien / Zürich (CET/CEST, Auto-Sommerzeit)</option>
        <option value="GMT0BST,M3.5.0/1,M10.5.0">London / Großbritannien (GMT/BST, Auto-Sommerzeit)</option>
        <option value="EET-2EEST,M3.5.0/3,M10.5.0/4">Osteuropa / Athen / Helsinki (EET/EEST, Auto-Sommerzeit)</option>
        <option value="EST5EDT,M3.2.0,M11.1.0">USA Ostküste (EST/EDT, Auto-Sommerzeit)</option>
        <option value="UTC+12">UTC-12 (Bakerinsel)</option>
        <option value="UTC+11">UTC-11</option>
        <option value="UTC+10">UTC-10 (Hawaii)</option>
        <option value="UTC+9">UTC-9 (Alaska)</option>
        <option value="UTC+8">UTC-8 (US Pacific)</option>
        <option value="UTC+7">UTC-7 (US Mountain)</option>
        <option value="UTC+6">UTC-6 (US Central)</option>
        <option value="UTC+5">UTC-5 (US Eastern)</option>
        <option value="UTC+4">UTC-4 (Atlantic)</option>
        <option value="UTC+3">UTC-3 (Brasilien / Argentinien)</option>
        <option value="UTC+2">UTC-2</option>
        <option value="UTC+1">UTC-1 (Azoren / Kap Verde)</option>
        <option value="UTC0">UTC±0 (Koordinierte Weltzeit)</option>
        <option value="UTC-1">UTC+1 (MEZ / Winterzeit fest)</option>
        <option value="UTC-2">UTC+2 (MESZ / Sommerzeit fest)</option>
        <option value="UTC-3">UTC+3 (Moskau / Ostafrika)</option>
        <option value="UTC-4">UTC+4 (Dubai / Golf)</option>
        <option value="UTC-5">UTC+5 (Pakistan)</option>
        <option value="UTC-5:30">UTC+5:30 (Indien)</option>
        <option value="UTC-6">UTC+6</option>
        <option value="UTC-7">UTC+7 (Bangkok / Jakarta)</option>
        <option value="UTC-8">UTC+8 (Peking / Singapur / Perth)</option>
        <option value="UTC-9">UTC+9 (Tokio / Seoul)</option>
        <option value="UTC-9:30">UTC+9:30 (Zentralaustralien)</option>
        <option value="UTC-10">UTC+10 (Sydney fest)</option>
        <option value="UTC-11">UTC+11</option>
        <option value="UTC-12">UTC+12 (Neuseeland fest)</option>
        <option value="UTC-13">UTC+13</option>
        <option value="UTC-14">UTC+14</option>
      </select>
      <label>POSIX-Zeitzone (TZ)</label>
      <input type="text" id="tz_input" name="timezone" value="%TIMEZONE%" maxlength="64" oninput="syncTzPreset()" required>
      <p class="hint">Hinweis: Im POSIX-TZ-Format haben feste Offsets umgekehrte Vorzeichen (z. B. UTC+1 = <code>UTC-1</code>, UTC-5 = <code>UTC+5</code>). Die Auswahl oben trägt automatisch den passenden Wert ein.</p>
      <button class="action" type="submit">Zeiteinstellungen speichern</button>
    </form>
  </div>

  <div class="card tab hidden" id="smtp">
    <h2>SMTP E-Mail-Versand</h2>
    <form method="POST" action="/save">
      <input type="hidden" name="smtp_config" value="1">
      <label>SMTP Host</label>
      <input type="text" name="smtp_host" value="%SMTP_HOST%">
      <label>SMTP Port</label>
      <input type="number" name="smtp_port" value="%SMTP_PORT%">
      <label>Absender E-Mail</label>
      <input type="email" name="smtp_email" value="%SMTP_EMAIL%">
      <label>SMTP Passwort</label>
      <input type="password" name="smtp_password" autocomplete="new-password" placeholder="Leer lassen = unverändert">
      <label>Empfänger (kommagetrennt)</label>
      <textarea name="recipients">%RECIPIENTS%</textarea>
      <label>Betreff</label>
      <input type="text" name="subject" value="%SUBJECT%">
      <label>Nachrichtentext</label>
      <textarea name="body">%BODY%</textarea>
      <label class="sw"><input type="checkbox" name="mail_attach_image" %MAIL_ATTACH_IMAGE%><span class="sl"></span><span>Mit Bild senden (Kamerabild als E-Mail-Anhang)</span></label>
      <button class="action" type="submit">Speichern</button>
    </form>
  </div>

  <div class="card tab hidden" id="ntfy">
    <h2>ntfy Push-Einstellungen</h2>
    <form method="POST" action="/save">
      <input type="hidden" name="ntfy_config" value="1">
      <label>ntfy-Adresse für Alarme (leer = aus)</label>
      <input type="text" name="ntfy_url" value="%NTFY_URL%" maxlength="256" placeholder="https://ntfy.sh/MeinThema">
      <label class="sw"><input type="checkbox" name="ntfy_attach_image" %NTFY_ATTACH_IMAGE%><span class="sl"></span><span>Mit Bild senden (Kamerabild an Alarm-Push anhängen)</span></label>
      <p>Alarme werden als Push-Nachricht an dieses Thema gesendet (funktioniert auch ohne SMTP). Bei öffentlichen Servern einen schwer erratbaren Themennamen wählen.</p>
      <label>Separates ntfy-Thema für den Verlauf (leer = aus)</label>
      <input type="text" name="history_ntfy_url" value="%HISTORY_NTFY_URL%" maxlength="256" placeholder="https://ntfy.sh/MeinVerlaufsthema">
      <p>Neue Verlaufseinträge werden zusätzlich an dieses Thema gesendet. Ein separates geheimes Thema verwenden.</p>
      <button class="action" type="submit">Speichern</button>
    </form>
  </div>

  <div class="card tab hidden" id="telegram">
    <h2>Telegram Bot-Einstellungen</h2>
    <form method="POST" action="/save">
      <input type="hidden" name="telegram_config" value="1">
      <label class="sw"><input type="checkbox" name="telegram_enabled" %TELEGRAM_ENABLED%><span class="sl"></span><span>Telegram aktivieren</span></label>
      <label class="sw"><input type="checkbox" name="telegram_attach_image" %TELEGRAM_ATTACH_IMAGE%><span class="sl"></span><span>Mit Bild senden (Kamerabild als Foto senden)</span></label>
      <label class="sw"><input type="checkbox" name="telegram_commands" %TELEGRAM_COMMANDS%><span class="sl"></span><span>Chat-Befehle erlauben (<code>take photo</code>, <code>/foto</code>, <code>/temp</code>, <code>/status</code>)</span></label>
      <label>Bot-Token</label>
      <input type="password" name="telegram_token" autocomplete="new-password" maxlength="160" placeholder="Leer lassen = unverändert">
      <label class="sw"><input type="checkbox" name="telegram_clear_token"><span class="sl"></span><span>Gespeichertes Bot-Token löschen</span></label>
      <label>Chat-ID oder @Kanalname</label>
      <input type="text" name="telegram_chat_id" value="%TELEGRAM_CHAT_ID%" maxlength="64">
      <p>Alarme, Testnachrichten und neue Verlaufseinträge werden an diesen Chat gesendet. Das Token wird unverschlüsselt auf dem Gerät gespeichert.</p>
      <button class="action" type="submit">Speichern</button>
    </form>
  </div>

  <div class="card tab hidden" id="login">
    <h2>Web-Login</h2>
    <form method="POST" action="/save">
      <label>Benutzername</label>
      <input type="text" name="web_user" value="%WEB_USER%">
      <label>Neues Passwort</label>
      <input type="password" name="web_pass" autocomplete="new-password" placeholder="Leer lassen = unverändert">
      <button class="action" type="submit">Speichern</button>
    </form>
  </div>

  <div class="card tab hidden" id="io">
    <h2>I/O &amp; Hardware-Trigger</h2>
    <p>%IO_PIN_HINT% Verwende -1 zum Deaktivieren. Pin-Änderungen werden nach einem Neustart wirksam; Eingangs-Namen gelten sofort.</p>
    <form method="POST" action="/save">
      <h3>IN1 – Rücksetzen</h3>
      <label>GPIO-Pin IN1 (Standard: 1)</label>
      <input type="number" name="trigger_reset_pin" value="%TRIGGER_RESET%">
      <label>Aktiv bei</label>
      <select name="trigger_reset_active_high">
        <option value="0" %TRIGGER_RESET_LOW%>LOW aktiv</option>
        <option value="1" %TRIGGER_RESET_HIGH%>HIGH aktiv</option>
      </select>

      <h3>IN2 – Alarm-Eingang</h3>
      <label>Name des Eingangs IN2</label>
      <input type="text" name="trigger_in2_name" value="%IN2_NAME%" maxlength="40" required>
      <label>GPIO-Pin IN2 (Standard: 2)</label>
      <input type="number" name="trigger_set_pin" value="%TRIGGER_SET%">
      <label>Aktiv bei</label>
      <select name="trigger_set_active_high">
        <option value="0" %TRIGGER_SET_LOW%>LOW aktiv</option>
        <option value="1" %TRIGGER_SET_HIGH%>HIGH aktiv</option>
      </select>
      <label>Kontaktart für das Schaltbild</label>
      <select name="trigger_set_contact_nc">
        <option value="0" %TRIGGER_SET_CONTACT_NO%>Schließer (NO)</option>
        <option value="1" %TRIGGER_SET_CONTACT_NC%>Öffner (NC)</option>
      </select>
      <label>Symbol für die Status-Grafik</label>
      <select name="trigger_in2_symbol">
        <option value="door" %IN2_SYM_DOOR%>Tür</option>
        <option value="window" %IN2_SYM_WINDOW%>Fenster</option>
        <option value="gate" %IN2_SYM_GATE%>Tor / Garagentor</option>
        <option value="switch" %IN2_SYM_SWITCH%>Schalter / Taster</option>
        <option value="contact" %IN2_SYM_CONTACT%>Kontakt / Relais</option>
        <option value="motion" %IN2_SYM_MOTION%>Sensor / Bewegung</option>
        <option value="temp" %IN2_SYM_TEMP%>Temperatur / Alarm</option>
        <option value="water" %IN2_SYM_WATER%>Wasser / Feuchte</option>
      </select>

      <h3>IN3 – Alarm-Eingang</h3>
      <label>Name des Eingangs IN3</label>
      <input type="text" name="trigger_in3_name" value="%IN3_NAME%" maxlength="40" required>
      <label>GPIO-Pin IN3 (Standard: 3)</label>
      <input type="number" name="trigger_in3_pin" value="%TRIGGER_IN3%">
      <label>Aktiv bei</label>
      <select name="trigger_in3_active_high">
        <option value="0" %TRIGGER_IN3_LOW%>LOW aktiv</option>
        <option value="1" %TRIGGER_IN3_HIGH%>HIGH aktiv</option>
      </select>
      <label>Kontaktart für das Schaltbild</label>
      <select name="trigger_in3_contact_nc">
        <option value="0" %TRIGGER_IN3_CONTACT_NO%>Schließer (NO)</option>
        <option value="1" %TRIGGER_IN3_CONTACT_NC%>Öffner (NC)</option>
      </select>
      <label>Symbol für die Status-Grafik</label>
      <select name="trigger_in3_symbol">
        <option value="door" %IN3_SYM_DOOR%>Tür</option>
        <option value="window" %IN3_SYM_WINDOW%>Fenster</option>
        <option value="gate" %IN3_SYM_GATE%>Tor / Garagentor</option>
        <option value="switch" %IN3_SYM_SWITCH%>Schalter / Taster</option>
        <option value="contact" %IN3_SYM_CONTACT%>Kontakt / Relais</option>
        <option value="motion" %IN3_SYM_MOTION%>Sensor / Bewegung</option>
        <option value="temp" %IN3_SYM_TEMP%>Temperatur / Alarm</option>
        <option value="water" %IN3_SYM_WATER%>Wasser / Feuchte</option>
      </select>

      <h3>Alarmausgang (IN5)</h3>
      <label>GPIO-Pin Alarmausgang (Standard C3: 5)</label>
      <input type="number" name="output_pin" value="%OUTPUT_PIN%">
      <label class="sw"><input type="checkbox" name="reset_on_mail" %RESET_ON_MAIL%><span class="sl"></span><span>Ausgang nach erfolgreichem Alarmversand zurücksetzen</span></label>
      <label class="sw"><input type="checkbox" name="output_blink" %OUTPUT_BLINK%><span class="sl"></span><span>Ausgang im aktiven Zustand blinken (1 Hz)</span></label>
      <button class="action" type="submit">Speichern</button>
    </form>
    <hr style="border:0; border-top:1px solid var(--border); margin:22px 0;">
    <h3>Ausgang testen</h3>
    <p class="hint">Testet den konfigurierten Signal-Ausgang (ohne E-Mail/Push auszulösen). Aktueller Status: <strong id="io_tab_out_state" style="color:var(--text);">...</strong></p>
    <div class="cam-bar">
      <button type="button" class="action" onclick="testOutput('pulse')">Ausgang testen (5 s)</button>
      <button type="button" class="action btn-sec" onclick="testOutput('toggle')">Ausgang ein/aus schalten</button>
      <button type="button" class="action btn-sec" onclick="resetOutput()">Ausgang zurücksetzen</button>
    </div>
    <hr style="border:0; border-top:1px solid var(--border); margin:22px 0;">
    <h3>Temperaturüberwachung (DS18B20)</h3>
    <p class="hint">1-Wire-Sensor mit 4,7 k&Omega; Pull-up an 3,3 V für Frostwächter oder Kühlaggregat-Überwachung. Aktueller Messwert: <strong id="io_temp_live" style="color:var(--text);">...</strong></p>
    <form method="POST" action="/save">
      <input type="hidden" name="temp_config" value="1">
      <label class="sw"><input type="checkbox" name="temp_enabled" %TEMP_ENABLED%><span class="sl"></span><span>Temperatursensor (DS18B20) aktivieren</span></label>
      <label>Bezeichnung / Ort</label>
      <input type="text" name="temp_name" value="%TEMP_NAME%" maxlength="40" required>
      <label>GPIO-Pin DS18B20 (Standard C3: 4, S3: 21; -1 = aus)</label>
      <input type="number" name="temp_pin" value="%TEMP_PIN%">
      <label class="sw"><input type="checkbox" name="temp_low_enabled" %TEMP_LOW_ENABLED%><span class="sl"></span><span>Frostwächter aktivieren (Alarm unter Min-Schwelle)</span></label>
      <label>Min-Schwelle in °C (Standard: 3.0)</label>
      <input type="number" step="0.1" name="temp_low_c" value="%TEMP_LOW_C%">
      <label class="sw"><input type="checkbox" name="temp_high_enabled" %TEMP_HIGH_ENABLED%><span class="sl"></span><span>Kühlungs-/Hitzealarm aktivieren (Alarm über Max-Schwelle)</span></label>
      <label>Max-Schwelle in °C (Standard: 8.0)</label>
      <input type="number" step="0.1" name="temp_high_c" value="%TEMP_HIGH_C%">
      <label>Hysterese in °C (Standard: 1.5)</label>
      <input type="number" step="0.1" name="temp_hyst_c" value="%TEMP_HYST_C%">
      <label>Verzögerung / Karenzzeit vor Alarm in Sekunden (0–3600, Standard: 300)</label>
      <input type="number" name="temp_delay_s" min="0" max="3600" value="%TEMP_DELAY_S%">
      <div class="cam-bar">
        <button class="action" type="submit">Temperatur speichern</button>
        <button type="button" class="action btn-sec" onclick="refreshTemperature(true)">Temperatur jetzt abfragen</button>
      </div>
    </form>
  </div>

  <div class="card tab hidden" id="test">
    <h2>Test-Launchpad</h2>
    <p>Jeder Benachrichtigungsweg kann einzeln oder zusammen direkt getestet werden.</p>
    <label>Kamerabild für Test</label>
    <select id="test_image_mode">
      <option value="0">Wie in den Einstellungen konfiguriert</option>
      <option value="1">Mit aktuellem Kamerabild testen</option>
      <option value="2">Ohne Kamerabild testen</option>
    </select>
    <div class="cam-bar" style="margin-top:20px;">
      <button type="button" class="action" data-test-ch="all" onclick="sendTest('all', this)">Alle Kanäle testen</button>
      <button type="button" class="action btn-sec" data-test-ch="mail" onclick="sendTest('mail', this)">Nur E-Mail (SMTP)</button>
      <button type="button" class="action btn-sec" data-test-ch="ntfy" onclick="sendTest('ntfy', this)">Nur ntfy Push</button>
      <button type="button" class="action btn-sec" data-test-ch="telegram" onclick="sendTest('telegram', this)">Nur Telegram</button>
    </div>
    <hr style="border:0; border-top:1px solid var(--border); margin:22px 0;">
    <h3>Hardware-Schnellaktionen</h3>
    <div class="cam-bar">
      <button type="button" class="action btn-sec" onclick="showTab('camera')">Kamera-Vorschau öffnen</button>
      <button type="button" class="action btn-sec" onclick="refreshTemperature(true)">Temperatur abfragen</button>
      <button type="button" class="action btn-sec" onclick="resetOutput()">Ausgang zurücksetzen</button>
    </div>
  </div>

  <div class="card tab hidden" id="about">
    <h2>Über dieses Projekt</h2>
    <p>Dieses System überwacht zwei Hardware-Trigger (z. B. Tür- und Fensterkontakte) und versendet Alarme sowie Testnachrichten unabhängig per E-Mail, ntfy und Telegram.</p>
    <p>In den getrennten Menüs „ntfy“ und „Telegram“ lassen sich beide Push-Kanäle eigenständig konfigurieren. Alle Einstellungen liegen persistent in LittleFS.</p>
    <h3>Credits</h3>
    <p><strong>Entwicklung &amp; Idee:</strong> Markus Strauß &bull; <strong>Umsetzung:</strong> mit Unterstützung von Gemini</p>
    <h3>Verwendete Bibliotheken</h3>
    <p>ESP-IDF HTTPS/HTTP Server &bull; ArduinoJson &bull; mbedTLS (TLS, SMTP &amp; ECDSA) &bull; WiFiClientSecure &amp; HTTPClient</p>
    <hr style="border:0; border-top:1px solid var(--border); margin:20px 0;">
    <h3>Firmware-Update (Web-OTA)</h3>
    <p class="hint">Kompilierte <code>firmware.bin</code> direkt über HTTPS einspielen:</p>
    <input type="file" id="ota_file" accept=".bin,application/octet-stream">
    <div class="ota-prog"><div id="ota_bar"></div></div>
    <div class="cam-bar">
      <button type="button" class="action" id="btn_ota" onclick="uploadOta()">Firmware flashen</button>
      <span id="ota_status" style="color:var(--muted); font-weight:600;"></span>
    </div>
  </div>

</div>
<div id="toast"></div>
<div id="modal" class="modal">
  <div class="modal-content">
    <h3 id="modal-msg">Info</h3>
    <div id="modal-buttons"><button onclick="hideModal()">OK</button></div>
  </div>
</div>
</body>
</html>
)rawliteral";

const char kChangePwdHtml[] = R"rawliteral(
<!DOCTYPE html>
<html lang="de">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>Passwort ändern</title>
<style>
  body { margin:0; padding:16px; box-sizing:border-box; font-family:sans-serif; background:#1a1a1a; color:#eee; display:flex; align-items:center; justify-content:center; min-height:100vh; }
  .card { box-sizing:border-box; background:#2b2b2b; padding:30px; border-radius:8px; width:100%; max-width:380px; overflow-wrap:anywhere; }
  label { display:block; margin-top:15px; }
  input { width:100%; padding:12px; margin-top:8px; box-sizing:border-box; font-size:16px; }
  button { margin-top:25px; padding:14px; width:100%; background:#b30000; color:white; border:0; font-size:18px; }
  .error { color:#fcc; }
</style>
</head>
<body><div class="card">
<h2>Passwort ändern</h2>
<p>Vor der weiteren Nutzung muss das Standardpasswort geändert werden.</p>
%PWD_ERROR%
<form method="POST" action="/change-password">
  <label>Neues Passwort</label>
  <input type="password" name="new_password" minlength="8" maxlength="128" autocomplete="new-password" required>
  <label>Passwort bestätigen</label>
  <input type="password" name="confirm_password" minlength="8" maxlength="128" autocomplete="new-password" required>
  <button type="submit">Passwort speichern</button>
</form>
<p><a href="/logout" style="color:#eee">Abmelden</a></p>
</div></body></html>
)rawliteral";

}  // namespace WebTemplates
