// The web page: Control, Shows, Sounds, Status and Settings tabs. Plain JavaScript over the /api WebSocket
// (the same JSON API the PC will use), so there's one way to drive Freddy.
#pragma once

const char PAGE_HTML[] = R"rawliteral(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<meta name="apple-mobile-web-app-capable" content="yes">
<title>Freddy</title>
<style>
:root{--bg:#f5f2ec;--card:#fff;--ink:#1d1b18;--mute:#6d665c;--line:#e2dccf;--accent:#c2410c;--accent-ink:#fff;
  --ok:#15803d;--bad:#c62828;--bad-soft:#fde4e4;--track:#ece6da;--fill:#c2410c}
@media (prefers-color-scheme:dark){:root{--bg:#121110;--card:#1e1c19;--ink:#eeeae3;--mute:#a39b8e;--line:#34302a;
  --accent:#fb923c;--accent-ink:#1a0f06;--ok:#4ade80;--bad:#ff6b6b;--bad-soft:#3a1717;--track:#2a2723;--fill:#fb923c}}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
body{margin:0;background:var(--bg);color:var(--ink);font:16px/1.4 -apple-system,system-ui,sans-serif}
header{position:sticky;top:0;z-index:5;background:var(--bg);border-bottom:1px solid var(--line);
  padding:10px max(16px,env(safe-area-inset-left)) 10px;display:flex;gap:12px;align-items:center;flex-wrap:wrap}
h1{font-size:20px;margin:0}
.dot{width:10px;height:10px;border-radius:50%;background:var(--bad);display:inline-block}
.dot.on{background:var(--ok)}
nav{display:flex;gap:4px;margin-left:auto}
nav button{border:0;background:none;color:var(--mute);font-family:inherit;font-weight:600;font-size:15px;padding:8px 12px;border-radius:8px}
nav button.sel{background:var(--card);color:var(--ink);box-shadow:0 0 0 1px var(--line)}
#stop{background:var(--bad);color:#fff;border:0;border-radius:12px;font-family:inherit;font-weight:800;font-size:18px;padding:12px 22px;letter-spacing:.06em}
main{max-width:1100px;margin:0 auto;padding:16px}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(320px,1fr));gap:14px}
.card{background:var(--card);border:1px solid var(--line);border-radius:16px;padding:16px}
.card h2{font-size:13px;text-transform:uppercase;letter-spacing:.07em;color:var(--mute);margin:0 0 12px}
.arms{display:grid;grid-template-columns:1fr 1fr;gap:16px}
.arm h3{margin:0 0 8px;font-size:17px}
.btn{display:inline-flex;justify-content:center;align-items:center;min-height:48px;padding:0 16px;border-radius:12px;
  border:1px solid var(--line);background:var(--bg);color:var(--ink);font-family:inherit;font-weight:600;font-size:16px;cursor:pointer}
.btn:active{transform:scale(.97)}
.btn.primary{background:var(--accent);color:var(--accent-ink);border-color:var(--accent)}
.btn:disabled{opacity:.45}
a.btn{text-decoration:none}
.btn.sel{outline:3px solid var(--accent);outline-offset:-3px}
.row{display:flex;gap:8px;flex-wrap:wrap;margin:8px 0}
.row .btn{flex:1}
.bar{height:10px;border-radius:5px;background:var(--track);overflow:hidden;margin:8px 0 4px}
.bar i{display:block;height:100%;background:var(--fill);width:0;transition:width .15s}
.sub{font-size:13px;color:var(--mute)}
input[type=range]{width:100%;height:44px;accent-color:var(--accent)}
.eyes{display:grid;grid-template-columns:repeat(5,1fr);gap:8px}
.track{position:relative;height:28px;border-radius:14px;background:var(--track);margin:12px 0 4px}
.track i{position:absolute;top:4px;width:20px;height:20px;border-radius:50%;background:var(--fill);transform:translateX(-50%);transition:left .1s}
#faults{display:none;background:var(--bad-soft);border:1px solid var(--bad);color:var(--ink);border-radius:12px;padding:10px 14px;margin-bottom:14px}
#faults b{color:var(--bad)}
#toast{position:fixed;left:50%;bottom:20px;transform:translateX(-50%);background:var(--ink);color:var(--bg);padding:10px 16px;border-radius:10px;opacity:0;transition:opacity .2s;pointer-events:none;max-width:90vw}
#toast.show{opacity:.92}
table{width:100%;border-collapse:collapse;font-variant-numeric:tabular-nums}
td{padding:6px 4px;border-bottom:1px solid var(--line)}
td:first-child{color:var(--mute)}
#log{font:12px/1.5 ui-monospace,monospace;max-height:340px;overflow:auto;margin:0;padding:0;list-style:none}
#log li.f{color:var(--bad)}
.set{display:grid;grid-template-columns:1fr 120px;gap:8px;align-items:center;margin:6px 0}
.set input{width:100%;padding:10px;border-radius:8px;border:1px solid var(--line);background:var(--bg);color:var(--ink);font:inherit}
.hide{display:none!important}
select.btn{appearance:auto;-webkit-appearance:menulist;text-align:left}
textarea{width:100%;min-height:380px;padding:10px;border-radius:10px;border:1px solid var(--line);background:var(--bg);color:var(--ink);
  font:13px/1.45 ui-monospace,monospace;tab-size:2;resize:vertical}
.showrow{display:flex;gap:8px;align-items:center;padding:8px 0;border-bottom:1px solid var(--line)}
.showrow div{flex:1;min-width:0}.showrow .btn{min-height:40px;padding:0 12px}
pre{font:12px/1.45 ui-monospace,monospace;white-space:pre-wrap;margin:8px 0 0}
@media (max-width:640px){.arms{grid-template-columns:1fr}nav{margin-left:0;width:100%}}
</style>
</head>
<body>
<header>
  <h1>Freddy</h1><span class="dot" id="conn" title="connection"></span><span class="sub" id="ver"></span>
  <nav><button data-tab="control" class="sel">Control</button><button data-tab="shows">Shows</button><button data-tab="sounds">Sounds</button><button data-tab="status">Status</button><button data-tab="settings">Settings</button></nav>
  <button id="stop">STOP</button>
</header>
<main>
<div id="faults"><b>Fault</b> <span id="faultText"></span> <button class="btn" id="clearFaults" style="min-height:36px;margin-left:8px">Clear</button></div>

<section id="tab-control" class="grid">
  <div class="card" style="grid-column:1/-1">
    <h2>Arms <span class="sub" style="text-transform:none;letter-spacing:0">(as you face him)</span></h2>
    <div class="arms">
      <div class="arm" data-side="R"><h3>Freddy's right</h3>
        <div class="row"><button class="btn primary" data-sh="up">Raise</button><button class="btn" data-sh="down">Lower</button></div>
        <div class="bar"><i></i></div><div class="sub sh-text">&nbsp;</div>
        <div class="sub" style="margin-top:12px">Elbow <span class="el-val"></span></div>
        <input type="range" class="el" step="10">
        <div class="row"><button class="btn" data-el="home">Elbow out</button><button class="btn" data-el="in">Elbow in</button></div>
      </div>
      <div class="arm" data-side="L"><h3>Freddy's left</h3>
        <div class="row"><button class="btn primary" data-sh="up">Raise</button><button class="btn" data-sh="down">Lower</button></div>
        <div class="bar"><i></i></div><div class="sub sh-text">&nbsp;</div>
        <div class="sub" style="margin-top:12px">Elbow <span class="el-val"></span></div>
        <input type="range" class="el" step="10">
        <div class="row"><button class="btn" data-el="home">Elbow out</button><button class="btn" data-el="in">Elbow in</button></div>
      </div>
    </div>
  </div>
  <div class="card">
    <h2>Eyes</h2>
    <div class="eyes">
      <button class="btn" data-eye="-100">&#9664;&#9664;</button><button class="btn" data-eye="-50">&#9664;</button>
      <button class="btn" data-eye="0">&#9679;</button><button class="btn" data-eye="50">&#9654;</button><button class="btn" data-eye="100">&#9654;&#9654;</button>
    </div>
    <div class="track"><i id="eyeDot" style="left:50%"></i></div>
    <div class="sub" id="eyeText">&nbsp;</div>
    <div class="row"><button class="btn" id="sweep">Sweep</button></div>
  </div>
  <div class="card">
    <h2>Eye lights</h2>
    <div class="row" id="ledFx">
      <button class="btn" data-fx="off">Off</button><button class="btn" data-fx="steady">On</button><button class="btn" data-fx="breathe">Breathe</button>
      <button class="btn" data-fx="flicker">Flicker</button><button class="btn" data-fx="stock_flicker">Strobe</button>
    </div>
    <div class="sub">Brightness <span id="ledVal"></span></div>
    <input type="range" id="ledLevel" min="0" max="100" step="5">
  </div>
  <div class="card">
    <h2>Shows</h2>
    <div class="row"><select class="btn" id="showSel" style="flex:2"></select><button class="btn primary" id="play">Play</button></div>
    <div class="bar"><i id="showBar"></i></div><div class="sub" id="showText">&nbsp;</div>
  </div>
  <div class="card">
    <h2>Sound</h2>
    <div class="row"><select class="btn" id="clipSel" style="flex:2"></select><button class="btn primary" id="clipPlay">Play</button><button class="btn" id="clipStop">Stop</button></div>
    <div class="sub">Volume <span id="volVal"></span></div>
    <input type="range" id="vol" min="0" max="100" step="5">
    <div class="sub" id="audioText">&nbsp;</div>
  </div>
  <div class="card">
    <h2>Everything</h2>
    <div class="row"><button class="btn primary" id="homeAll">Home everything</button></div>
    <div class="sub">Elbows out, arms down until they touch, eyes to center.</div>
  </div>
</section>

<section id="tab-shows" class="grid hide">
  <div class="card" style="grid-column:1/-1"><h2>Shows</h2><div id="showList"></div>
    <div class="row"><button class="btn" id="newShow">New show</button></div></div>
  <div class="card" style="grid-column:1/-1">
    <h2>Edit</h2>
    <label class="set" style="grid-template-columns:100px 1fr"><span>File name</span><input id="edName" placeholder="my-show" autocapitalize="off" autocorrect="off"></label>
    <textarea id="edText" spellcheck="false" autocapitalize="off" autocorrect="off"></textarea>
    <div class="row"><button class="btn primary" id="edSave">Save</button><button class="btn" id="edPlay">Save and play</button><button class="btn" id="edDelete">Delete</button></div>
    <div class="sub" id="edMsg">&nbsp;</div>
    <details><summary class="sub">Step reference</summary><pre>Each step runs at "t" seconds from the start. Optional: "length" (seconds), "rest": false (don't home at the end).
{"t": 0,   "do": "shoulder", "side": "R|L|both", "to": "up|down|0..1"}
{"t": 1,   "do": "elbow", "side": "R|L", "pos": within the Elbows limits (default R -700..290, L -690..-120), "ms": 200..5000}
{"t": 2,   "do": "eyes", "to": -100..100}       {"t": 2, "do": "eyes", "sweep": true|false}
{"t": 3,   "do": "leds", "effect": "off|steady|breathe|flicker|stock_flicker", "level": 0..100}
{"t": 9,   "do": "home"}
{"t": 4,   "do": "sound", "clip": "laugh"}     (a clip from the Sounds tab)   {"t": 9, "do": "sound", "stop": true}
Raising takes about 3.7 s (right) and 4.4 s (left); lowering about 2.5 to 3 s.</pre></details>
  </div>
</section>

<section id="tab-sounds" class="grid hide">
  <div class="card" style="grid-column:1/-1"><h2>Sounds</h2><div id="clipList"></div><div class="sub" id="clipSpace" style="margin-top:8px">&nbsp;</div></div>
  <div class="card" style="grid-column:1/-1"><h2>Add a sound</h2>
    <div class="sub">Any audio file this browser can play (MP3, M4A, WAV...). It's converted here to 16 kHz mono before uploading, about 32 KB per second.</div>
    <div class="row"><input type="file" id="clipFile" accept="audio/*,.wav,.mp3,.m4a,.aac,.ogg"></div>
    <label class="set" style="grid-template-columns:100px 1fr"><span>Name</span><input id="clipName" placeholder="laugh" autocapitalize="off" autocorrect="off"></label>
    <label class="sub" style="display:flex;gap:8px;align-items:center;margin:8px 0"><input type="checkbox" id="clipNorm" checked> Make it loud (scale the loudest moment to near full volume)</label>
    <div class="row"><button class="btn primary" id="clipUp">Add sound</button></div>
    <div class="bar"><i id="clipBar"></i></div><div class="sub" id="clipMsg">&nbsp;</div>
  </div>
</section>

<section id="tab-status" class="grid hide">
  <div class="card"><h2>Readings</h2><table id="readings"></table></div>
  <div class="card"><div style="display:flex;justify-content:space-between;align-items:center;margin-bottom:12px"><h2 style="margin:0">Log</h2><button class="btn" id="copyLog" style="padding:6px 12px;font-size:13px">Copy</button></div><ul id="log"></ul></div>
</section>

<section id="tab-settings" class="hide">
  <div class="card" id="lockCard" style="max-width:420px">
    <h2>Settings are locked</h2>
    <div class="set"><input id="pinIn" type="password" inputmode="numeric" placeholder="PIN"><button class="btn primary" id="unlock">Unlock</button></div>
  </div>
  <div id="settingsBody" class="grid hide">
    <div class="card"><h2>Arms</h2>
      <div class="row"><button class="btn primary" data-armcal="R">Calibrate right</button><button class="btn primary" data-armcal="L">Calibrate left</button></div>
      <div class="sub">Finds the bottom, raises (to the top switch, or for the raise time if the switches are off), then times how long lowering takes. Keep a hand near STOP the first time.</div>
    </div>
    <div class="card"><h2>Eyes</h2>
      <div class="row"><button class="btn primary" id="calib">Calibrate</button><button class="btn" id="swap">Swap left/right</button></div>
      <div class="sub">Calibrate runs the cam disc about 1.5 turns and finds full left, full right and center.</div>
    </div>
    <div class="card" id="setCard"><h2>Tuning</h2><div id="setList"></div>
      <div class="row"><button class="btn" id="resetSet">Reset to defaults</button></div></div>
    <div class="card"><h2>PIN</h2>
      <div class="set"><input id="newPin" type="password" inputmode="numeric" placeholder="New PIN (4-8)"><button class="btn" id="setPin">Change</button></div></div>
    <div class="card"><h2>Firmware update</h2>
      <div class="sub">Pick the .bin from Arduino IDE: Sketch &gt; Export Compiled Binary.</div>
      <div class="row"><input type="file" id="fw" accept=".bin"></div>
      <div class="row"><button class="btn primary" id="upload">Upload</button></div>
      <div class="bar"><i id="fwBar"></i></div><div class="sub" id="fwText">&nbsp;</div></div>
  </div>
</section>
</main>
<div id="toast"></div>

<script>
const $=s=>document.querySelector(s), $$=s=>[...document.querySelectorAll(s)];
let ws, nextId=1, st=null, pin='', unlocked=false, lastSeq=0, dragging=null;
function toast(t){const e=$('#toast');e.textContent=t;e.classList.add('show');clearTimeout(e.t);e.t=setTimeout(()=>e.classList.remove('show'),2500)}
function send(o){if(!ws||ws.readyState!==1){toast('Not connected');return}o.id=nextId++;ws.send(JSON.stringify(o))}
function connect(){
  ws=new WebSocket((location.protocol==='https:'?'wss://':'ws://')+location.host+'/api');
  ws.onopen=()=>{$('#conn').classList.add('on');if(unlocked&&pin)send({cmd:'unlock',pin})};
  ws.onclose=()=>{$('#conn').classList.remove('on');setTimeout(connect,1500)};
  ws.onmessage=e=>{const m=JSON.parse(e.data);
    if(m.evt==='state')render(m);
    else if(m.evt==='log')addLog(m.lines);
    else if(m.evt==='settings')renderSettings(m.defs);
    else if(m.evt==='error')toast(m.msg||'Error');
    else if(m.evt==='ack'&&m.msg==='unlocked'){unlocked=true;$('#lockCard').classList.add('hide');$('#settingsBody').classList.remove('hide');send({cmd:'settings'})}
  };
}
connect();

// tabs
$$('nav button').forEach(b=>b.onclick=()=>{$$('nav button').forEach(x=>x.classList.toggle('sel',x===b));
  $$('main>section').forEach(s=>s.classList.toggle('hide',s.id!=='tab-'+b.dataset.tab));
  if(b.dataset.tab==='settings'&&unlocked)send({cmd:'settings'});
  if(b.dataset.tab==='shows')loadShows();
  if(b.dataset.tab==='sounds')loadClips()});

// controls
$('#stop').onclick=()=>send({cmd:'stop'});
$('#homeAll').onclick=()=>send({cmd:'home'});
$('#clearFaults').onclick=()=>send({cmd:'clear_faults'});
$$('.arm').forEach(a=>{const side=a.dataset.side;
  a.querySelectorAll('[data-sh]').forEach(b=>b.onclick=()=>send({cmd:'shoulder',side,to:b.dataset.sh}));
  const r=a.querySelector('.el');
  r.oninput=()=>{dragging=r;a.querySelector('.el-val').textContent=r.value};
  r.onchange=()=>{dragging=null;send({cmd:'elbow',side,pos:+r.value})};
  a.querySelector('[data-el=home]').onclick=()=>send({cmd:'elbow',side,pos:st?st.elbows[side].min:-690});
  a.querySelector('[data-el=in]').onclick=()=>send({cmd:'elbow',side,pos:st?st.elbows[side].max:200});
});
$$('[data-eye]').forEach(b=>b.onclick=()=>send({cmd:'eyes',to:+b.dataset.eye}));
$('#sweep').onclick=()=>send({cmd:'eyes',sweep:!(st&&st.eyes.phase==='sweeping')});
$$('[data-fx]').forEach(b=>b.onclick=()=>send({cmd:'leds',effect:b.dataset.fx,level:+$('#ledLevel').value||80}));
$('#ledLevel').oninput=()=>{dragging=$('#ledLevel');$('#ledVal').textContent=$('#ledLevel').value+'%'};
$('#ledLevel').onchange=()=>{dragging=null;send({cmd:'leds',level:+$('#ledLevel').value})};

function render(m){st=m;$('#ver').textContent='v'+m.ver;
  const au=m.audio||{};$('#audioText').textContent=au.now?'Playing: '+au.now:'\u00a0';
  if(dragging!==$('#vol')){$('#vol').value=au.vol;$('#volVal').textContent=au.vol+'%'}
  const sh=m.show;$('#play').disabled=!!sh;$('#showBar').style.width=sh?Math.min(100,100*sh.t/Math.max(sh.len,0.5))+'%':'0';
  $('#showText').textContent=sh?`Playing ${sh.name}: ${sh.t.toFixed(1)} of ${sh.len.toFixed(1)} s`:'\u00a0';
  for(const side of ['R','L']){const a=$(`.arm[data-side=${side}]`),s=m.shoulders[side],e=m.elbows[side];
    a.querySelector('.bar i').style.width=(s.pos*100)+'%';
    a.querySelector('.sh-text').textContent=(s.homed?'':'position unknown \u00b7 ')+s.phase+(s.phase!=='idle'?' \u00b7 '+s.amps.toFixed(2)+' A':'');
    const r=a.querySelector('.el');r.min=e.min;r.max=e.max;if(dragging!==r){r.value=e.pos;a.querySelector('.el-val').textContent=e.pos}}
  const ey=m.eyes;$('#eyeDot').style.left=(50+ey.pct/2)+'%';
  $('#eyeText').textContent=!ey.sensor?'No angle sensor':!ey.magnet?'Sensor sees no magnet':!ey.cal?'Not calibrated (Settings)':ey.phase;
  $('#sweep').classList.toggle('sel',ey.phase==='sweeping');
  $$('[data-fx]').forEach(b=>b.classList.toggle('sel',b.dataset.fx===m.leds.effect));
  if(dragging!==$('#ledLevel')){$('#ledLevel').value=m.leds.level;$('#ledVal').textContent=m.leds.level+'%'}
  const f=m.faults||[];$('#faults').style.display=f.length?'block':'none';
  $('#faultText').textContent=f.map(x=>x.what+': '+x.why).join(' \u00b7 ');
  const rows=[['Motor rail',m.vmot.toFixed(1)+' V'],
    ['Right shoulder',`${m.shoulders.R.phase}, pos ${m.shoulders.R.pos.toFixed(2)}${m.shoulders.R.homed?'':' (unknown)'}, ${m.shoulders.R.amps.toFixed(2)} A, peak ${m.shoulders.R.peak.toFixed(2)} A${'swHome' in m.shoulders.R?', switches: '+(m.shoulders.R.swHome?'HOME':'home off')+' / '+(m.shoulders.R.swTop?'TOP':'top off'):''}`],
    ['Left shoulder',`${m.shoulders.L.phase}, pos ${m.shoulders.L.pos.toFixed(2)}${m.shoulders.L.homed?'':' (unknown)'}, ${m.shoulders.L.amps.toFixed(2)} A, peak ${m.shoulders.L.peak.toFixed(2)} A${'swHome' in m.shoulders.L?', switches: '+(m.shoulders.L.swHome?'HOME':'home off')+' / '+(m.shoulders.L.swTop?'TOP':'top off'):''}`],
    ['Elbows',`right ${m.elbows.R.pos}, left ${m.elbows.L.pos}`],
    ['Eyes',`${ey.sensor?'sensor ok':'no sensor'}, ${ey.magnet?'magnet ok':'no magnet'}, ${ey.cal?'calibrated':'not calibrated'}, ${ey.angle.toFixed(1)}\u00b0, ${ey.pct}%`],
    ['PIR',`${m.inputs.pir?'MOTION':'idle'} (${m.inputs.pirMv} mV)`],['Trigger',m.inputs.trig?'PRESSED':'idle'],
    ['WiFi',m.ip+(m.rssi?` (${m.rssi} dBm)`:' (access point)')],['Firmware','v'+m.ver+(m.booted?'':' (starting up)')]];
  $('#readings').innerHTML=rows.map(r=>`<tr><td>${r[0]}</td><td>${r[1]}</td></tr>`).join('');
}
function addLog(lines){const ul=$('#log');for(const l of lines){if(l.seq<=lastSeq)continue;lastSeq=l.seq;
  const li=document.createElement('li');if(l.fault)li.className='f';li.textContent=(l.ms/1000).toFixed(1)+'s  '+l.text;ul.prepend(li)}
  while(ul.children.length>80)ul.lastChild.remove()}

// shows
let shows=[];
const TEMPLATE=`{
  "name": "My show",
  "steps": [
    {"t": 0.0, "do": "leds", "effect": "steady", "level": 80},
    {"t": 0.5, "do": "shoulder", "side": "R", "to": "up"},
    {"t": 1.5, "do": "elbow", "side": "R", "pos": 200, "ms": 1000},
    {"t": 6.0, "do": "elbow", "side": "R", "pos": -700, "ms": 1200},
    {"t": 6.5, "do": "shoulder", "side": "R", "to": "down"}
  ]
}`;
function esc(t){return String(t).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]))}
async function loadShows(){try{shows=await (await fetch('/shows')).json()}catch(e){toast('Couldn\'t load shows');return}
  const sel=$('#showSel'),cur=sel.value;
  sel.innerHTML=shows.map(s=>`<option value="${esc(s.name)}">${esc(s.title)}</option>`).join('')||'<option value="">(no shows)</option>';
  if(shows.some(s=>s.name===cur))sel.value=cur;
  $('#showList').innerHTML=shows.map(s=>`<div class="showrow"><div><b>${esc(s.title)}</b><div class="sub">${esc(s.name)} \u00b7 ${s.steps} steps \u00b7 ${(+s.length).toFixed(1)} s</div></div>
    <button class="btn primary" data-play="${esc(s.name)}">Play</button><button class="btn" data-edit="${esc(s.name)}">Edit</button></div>`).join('')||'<div class="sub">No shows yet.</div>';
  $$('[data-play]').forEach(b=>b.onclick=()=>send({cmd:'show',name:b.dataset.play}));
  $$('[data-edit]').forEach(b=>b.onclick=()=>editShow(b.dataset.edit))}
async function editShow(n){const r=await fetch('/show?name='+encodeURIComponent(n));if(!r.ok){toast('Couldn\'t open '+n);return}
  $('#edName').value=n;$('#edText').value=await r.text();$('#edMsg').textContent='\u00a0'}
async function saveShow(){const n=$('#edName').value.trim(),t=$('#edText').value;
  if(!/^[a-z0-9_-]{1,24}$/.test(n)){$('#edMsg').textContent='File name: 1 to 24 of a-z, 0-9, _ and -';return false}
  try{JSON.parse(t)}catch(e){$('#edMsg').textContent='Not valid JSON: '+e.message;return false}
  const r=await fetch('/show?name='+encodeURIComponent(n),{method:'POST',headers:{'Content-Type':'application/json'},body:t});
  const msg=await r.text();$('#edMsg').textContent=r.ok?'Saved':'Not saved: '+msg;if(r.ok)loadShows();return r.ok}
$('#edSave').onclick=saveShow;
$('#edPlay').onclick=async()=>{if(await saveShow())send({cmd:'show',name:$('#edName').value.trim()})};
$('#edDelete').onclick=async()=>{const n=$('#edName').value.trim();if(!n||!confirm('Delete '+n+'?'))return;
  const r=await fetch('/show?name='+encodeURIComponent(n),{method:'DELETE'});$('#edMsg').textContent=r.ok?'Deleted':await r.text();
  if(r.ok){$('#edName').value='';$('#edText').value=''}loadShows()};
$('#newShow').onclick=()=>{$('#edName').value='';$('#edText').value=TEMPLATE;$('#edMsg').textContent='Pick a file name, then Save';$('#edName').focus()};
$('#play').onclick=()=>{const n=$('#showSel').value;if(n)send({cmd:'show',name:n})};
loadShows();

// sounds
$('#vol').oninput=()=>{dragging=$('#vol');$('#volVal').textContent=$('#vol').value+'%'};
$('#vol').onchange=()=>{dragging=null;send({cmd:'volume',level:+$('#vol').value})};
$('#clipPlay').onclick=()=>{const c=$('#clipSel').value;if(c)send({cmd:'sound',clip:c})};
$('#clipStop').onclick=()=>send({cmd:'sound',stop:true});
async function loadClips(){let d;try{d=await (await fetch('/clips')).json()}catch(e){toast('Couldn\'t load sounds');return}
  const sel=$('#clipSel'),cur=sel.value;
  sel.innerHTML=d.clips.map(c=>`<option value="${esc(c.name)}">${esc(c.name)} (${c.seconds.toFixed(1)} s)</option>`).join('')||'<option value="">(no sounds yet)</option>';
  if(d.clips.some(c=>c.name===cur))sel.value=cur;
  $('#clipList').innerHTML=d.clips.map(c=>`<div class="showrow"><div><b>${esc(c.name)}</b><div class="sub">${c.seconds.toFixed(1)} s \u00b7 ${Math.round(c.bytes/1024)} KB</div></div>
    <button class="btn primary" data-cplay="${esc(c.name)}">Play</button><a class="btn" href="/clip?name=${encodeURIComponent(c.name)}" download="${esc(c.name)}.wav">Save</a><button class="btn" data-cdel="${esc(c.name)}">Delete</button></div>`).join('')||'<div class="sub">No sounds yet.</div>';
  $('#clipSpace').textContent=`${(d.free/1048576).toFixed(1)} MB free of ${(d.total/1048576).toFixed(1)} MB (about ${Math.floor(d.free/32000/60)} min of sound)`;
  $$('[data-cplay]').forEach(b=>b.onclick=()=>send({cmd:'sound',clip:b.dataset.cplay}));
  $$('[data-cdel]').forEach(b=>b.onclick=async()=>{if(!confirm('Delete '+b.dataset.cdel+'?'))return;
    const r=await fetch('/clip?name='+encodeURIComponent(b.dataset.cdel),{method:'DELETE'});if(!r.ok)toast(await r.text());loadClips()})}
$('#clipFile').onchange=()=>{const f=$('#clipFile').files[0];if(f&&!$('#clipName').value)
  $('#clipName').value=f.name.replace(/\.[^.]*$/,'').toLowerCase().replace(/[^a-z0-9_-]+/g,'-').replace(/^-+|-+$/g,'').slice(0,24)};
// Decode with the browser, resample to 16 kHz mono, (optionally) normalize, and write a 16-bit WAV.
async function toWav(file,normalize){
  const data=await file.arrayBuffer(),AC=window.AudioContext||window.webkitAudioContext,ac=new AC();
  const audio=await new Promise((ok,bad)=>ac.decodeAudioData(data,ok,bad));if(ac.close)ac.close();
  const rate=16000,len=Math.max(1,Math.ceil(audio.duration*rate));
  const OAC=window.OfflineAudioContext||window.webkitOfflineAudioContext,oac=new OAC(1,len,rate);
  const src=oac.createBufferSource();src.buffer=audio;src.connect(oac.destination);src.start(0);
  const out=await new Promise(ok=>{oac.oncomplete=e=>ok(e.renderedBuffer);const p=oac.startRendering();if(p&&p.then)p.then(ok)});
  const d=out.getChannelData(0);let peak=0;for(let i=0;i<d.length;i++)peak=Math.max(peak,Math.abs(d[i]));
  const g=normalize&&peak>0.001?0.95/peak:1,buf=new ArrayBuffer(44+len*2),v=new DataView(buf);
  const str=(o,t)=>{for(let i=0;i<t.length;i++)v.setUint8(o+i,t.charCodeAt(i))};
  str(0,'RIFF');v.setUint32(4,36+len*2,true);str(8,'WAVE');str(12,'fmt ');v.setUint32(16,16,true);v.setUint16(20,1,true);v.setUint16(22,1,true);
  v.setUint32(24,rate,true);v.setUint32(28,rate*2,true);v.setUint16(32,2,true);v.setUint16(34,16,true);str(36,'data');v.setUint32(40,len*2,true);
  for(let i=0;i<len;i++)v.setInt16(44+i*2,Math.round(Math.max(-1,Math.min(1,d[i]*g))*32767),true);
  return {blob:new Blob([buf],{type:'audio/wav'}),seconds:len/rate}}
$('#clipUp').onclick=async()=>{const f=$('#clipFile').files[0],n=$('#clipName').value.trim(),msg=$('#clipMsg');
  if(!f){msg.textContent='Pick a file first';return}
  if(!/^[a-z0-9_-]{1,24}$/.test(n)){msg.textContent='Name: 1 to 24 of a-z, 0-9, _ and -';return}
  msg.textContent='Converting...';let w;
  try{w=await toWav(f,$('#clipNorm').checked)}catch(e){msg.textContent='This browser can\'t read that file ('+(e&&e.message||e)+')';return}
  msg.textContent=`Uploading ${w.seconds.toFixed(1)} s...`;
  const x=new XMLHttpRequest();x.open('POST','/clip?name='+encodeURIComponent(n));x.setRequestHeader('Content-Type','audio/wav');
  x.upload.onprogress=e=>{if(e.lengthComputable)$('#clipBar').style.width=(100*e.loaded/e.total)+'%'};
  x.onload=()=>{msg.textContent=x.status===200?`Added "${n}" (${w.seconds.toFixed(1)} s)`:'Not saved: '+x.responseText;$('#clipBar').style.width='0';
    if(x.status===200){$('#clipFile').value='';$('#clipName').value='';loadClips()}};
  x.onerror=()=>{msg.textContent='Upload failed'};x.send(w.blob)};
loadClips();

// settings
$('#unlock').onclick=()=>{pin=$('#pinIn').value;send({cmd:'unlock',pin})};
$('#pinIn').onkeydown=e=>{if(e.key==='Enter')$('#unlock').click()};
$('#calib').onclick=()=>send({cmd:'eyes_calibrate'});
$$('[data-armcal]').forEach(b=>b.onclick=()=>send({cmd:'arm_calibrate',side:b.dataset.armcal}));
$('#swap').onclick=()=>send({cmd:'eyes_swap'});
$('#resetSet').onclick=()=>{if(confirm('Reset all tuning to defaults?')){send({cmd:'settings_reset'});setTimeout(()=>send({cmd:'settings'}),300)}};
$('#setPin').onclick=()=>{const n=$('#newPin').value;send({cmd:'pin',new:n});pin=n;$('#newPin').value=''};
function renderSettings(defs){let h='',g='';for(const d of defs){if(d.group!==g){g=d.group;h+=`<div class="sub" style="margin-top:12px;font-weight:600">${g}</div>`}
  h+=`<label class="set"><span>${d.label}</span><input type="number" data-key="${d.key}" value="${+d.value.toFixed(3)}" min="${d.min}" max="${d.max}" step="${d.step}"></label>`}
  $('#setList').innerHTML=h;
  $$('#setList input').forEach(i=>i.onchange=()=>send({cmd:'set',key:i.dataset.key,value:+i.value}))}
// Copy the log (newest first, as shown). navigator.clipboard needs HTTPS, so fall back to execCommand.
$('#copyLog').onclick=()=>{const t=$$('#log li').map(l=>l.textContent).join('\n');if(!t){toast('Log is empty');return}
  const done=()=>toast('Log copied'),old=()=>{const a=document.createElement('textarea');a.value=t;a.setAttribute('readonly','');
    a.style.cssText='position:fixed;top:0;left:0;opacity:0';document.body.appendChild(a);a.select();a.setSelectionRange(0,t.length);
    let ok=false;try{ok=document.execCommand('copy')}catch(e){}a.remove();ok?done():toast('Copy failed')};
  if(navigator.clipboard&&window.isSecureContext)navigator.clipboard.writeText(t).then(done,old);else old()};
$('#upload').onclick=()=>{const f=$('#fw').files[0];if(!f){toast('Pick a .bin first');return}
  const x=new XMLHttpRequest();x.open('POST','/update');x.setRequestHeader('X-PIN',pin);
  x.upload.onprogress=e=>{if(e.lengthComputable){$('#fwBar').style.width=(100*e.loaded/e.total)+'%';$('#fwText').textContent=Math.round(100*e.loaded/e.total)+'%'}};
  x.onload=()=>{$('#fwText').textContent=x.status===200?'Done: Freddy is restarting':'Failed: '+x.responseText};
  x.onerror=()=>{$('#fwText').textContent='Upload failed'};
  const fd=new FormData();fd.append('firmware',f);x.send(fd)};
</script>
</body>
</html>
)rawliteral";
