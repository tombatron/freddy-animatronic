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
textarea.say{min-height:72px;font-size:16px;line-height:1.4;font-family:inherit}
.inp{flex:2;min-height:48px;padding:0 12px;border-radius:12px;border:1px solid var(--line);background:var(--bg);color:var(--ink);font:inherit}
.tl{overflow-x:auto;border:1px solid var(--line);border-radius:12px;margin:8px 0;-webkit-overflow-scrolling:touch}
.tl-in{position:relative}
.lane{display:flex;height:46px;border-bottom:1px solid var(--line)}
.lane.ruler{height:22px}
.lab{position:sticky;left:0;z-index:2;flex:0 0 110px;width:110px;box-sizing:border-box;background:var(--card);font-size:12px;padding:4px 8px;display:flex;align-items:center;border-right:1px solid var(--line)}
.lt{position:relative;flex:none;touch-action:pan-x;height:100%}
.tick{position:absolute;top:3px;font-size:10px;color:var(--mute);border-left:1px solid var(--line);padding-left:3px;height:16px}
.blk{position:absolute;top:5px;height:34px;border-radius:8px;padding:0 8px;font-size:12px;line-height:34px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;
  color:#111;cursor:grab;touch-action:none;user-select:none;-webkit-user-select:none;box-sizing:border-box}
.blk.sel{outline:3px solid var(--ink)}
.blk.shR,.blk.shL{background:#f4a259}.blk.elR,.blk.elL{background:#e9c46a}.blk.eyes{background:#8ecae6}.blk.leds{background:#cdb4db}.blk.snd{background:#95d5b2}.blk.all{background:#bbb}
.from{position:absolute;top:0;bottom:0;width:2px;background:#2a9d8f;z-index:3;pointer-events:none}
.lane.ruler .lt{cursor:pointer}
.ph{position:absolute;top:0;bottom:0;width:2px;background:#e63946;z-index:3;pointer-events:none}
.stepEd{border:1px solid var(--line);border-radius:12px;padding:10px;margin:8px 0}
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
    <h2>Say something</h2>
    <textarea id="sayText" class="say" placeholder="I always come back." autocapitalize="sentences"></textarea>
    <div class="row" id="voices"><button class="btn sel" data-voice="creepy">Creepy</button><button class="btn" data-voice="demon">Demon</button>
      <button class="btn" data-voice="robot">Robot</button><button class="btn" data-voice="plain">Plain</button></div>
    <div class="row"><select class="btn" id="sayModel" style="flex:1">
      <option value="ryan">Ryan (deep, American)</option><option value="joe">Joe (American)</option><option value="norman">Norman (older, American)</option>
      <option value="alan">Alan (British)</option><option value="northern">Northern English</option><option value="espeak">Classic robot (instant, no download)</option></select></div>
    <div class="sub">Speed <span id="speedVal"></span></div>
    <input type="range" id="speed" min="0.5" max="1.3" step="0.05">
    <div class="row"><button class="btn primary" id="sayGo">Say it</button><button class="btn" id="sayHear">Hear it here</button></div>
    <div class="row"><input id="sayName" class="inp" placeholder="sound name" autocapitalize="off" autocorrect="off"><button class="btn" id="saySave">Save as sound</button></div>
    <div class="sub" id="sayMsg">&nbsp;</div>
  </div>
  <div class="card hide" id="talkCard">
    <h2>Talk as Freddy</h2>
    <div class="sub">Your voice through the same effects (pick one above), out of Freddy's speaker. About half a second behind, so take turns.</div>
    <div class="row"><button class="btn primary" id="talk">Start talking</button></div>
    <div class="bar"><i id="talkLevel"></i></div><div class="sub" id="talkMsg">&nbsp;</div>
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
  <div class="card" style="grid-column:1/-1" id="builder">
    <h2>Show builder <span id="bDirty" class="sub"></span></h2>
    <div class="row"><input id="bTitle" class="inp" placeholder="Show title"><input id="edName" class="inp" placeholder="file-name" autocapitalize="off" autocorrect="off" style="flex:1"></div>
    <div class="row"><button class="btn primary" id="edPlay">Save and play</button><button class="btn" id="edSave">Save</button>
      <button class="btn" id="bZoomOut" aria-label="Zoom out">&minus;</button><button class="btn" id="bZoomIn" aria-label="Zoom in">+</button></div>
    <div class="sub">Tap a lane to add a step there. Drag a step to move it; tap it to change it. Tap the time ruler to play from that point (Freddy gets into position first).</div>
    <div class="tl" id="tl"><div class="tl-in" id="tlIn"></div></div>
    <div class="stepEd hide" id="stepEd"></div>
    <div class="sub" id="edMsg">&nbsp;</div>
    <label class="sub" style="display:flex;gap:8px;align-items:center;margin:8px 0"><input type="checkbox" id="bRest" checked> Home everything when the show ends</label>
    <details id="jsonBox"><summary class="sub">Edit as JSON</summary>
      <textarea id="edText" spellcheck="false" autocapitalize="off" autocorrect="off"></textarea>
      <div class="row"><button class="btn" id="bApply">Use this JSON</button><button class="btn" id="edDelete">Delete show</button></div>
      <pre>Each step runs at "t" seconds from the start. Optional: "length" (seconds), "rest": false (don't home at the end).
{"t": 0,   "do": "shoulder", "side": "R|L|both", "to": "up|down|0..1"}
{"t": 1,   "do": "elbow", "side": "R|L", "pos": within the Elbows limits (default R -700..290, L -690..-120), "ms": 200..5000}
{"t": 2,   "do": "eyes", "to": -100..100}       {"t": 2, "do": "eyes", "sweep": true|false}
{"t": 3,   "do": "leds", "effect": "off|steady|breathe|flicker|stock_flicker", "level": 0..100}
{"t": 9,   "do": "home"}
{"t": 4,   "do": "sound", "clip": "laugh"}     (a clip from the Sounds tab)   {"t": 9, "do": "sound", "stop": true}
{"t": 5,   "do": "say", "text": "Come closer", "voice": "creepy|demon|robot|plain", "speaker": "ryan|joe|norman|alan|northern|espeak", "speed": 0.8}
           (spoken when you save; speaker defaults to ryan, speed to 1 = normal)</pre>
    </details>
  </div>
</section>

<section id="tab-sounds" class="grid hide">
  <div class="card" style="grid-column:1/-1"><h2>Sounds</h2><div id="clipList"></div><div class="sub" id="clipSpace" style="margin-top:8px">&nbsp;</div></div>
  <div class="card" style="grid-column:1/-1"><h2>Add a sound</h2>
    <div class="sub">Any audio file this browser can play (MP3, M4A, WAV...). It's converted here to 16 kHz mono before uploading, about 32 KB per second.</div>
    <div class="row"><input type="file" id="clipFile" accept="audio/*,.wav,.mp3,.m4a,.aac,.ogg"></div>
    <label class="set" style="grid-template-columns:100px 1fr"><span>Name</span><input id="clipName" placeholder="laugh" autocapitalize="off" autocorrect="off"></label>
    <label class="set" style="grid-template-columns:100px 1fr"><span>Effect</span><select id="clipFx" class="btn" style="text-align:left">
      <option value="none">None</option><option value="creepy">Creepy</option><option value="demon">Demon</option><option value="robot">Robot</option></select></label>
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
  if(b.dataset.tab==='shows'){loadShows();loadClips()}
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
  if(typeof bShowState==='function')bShowState(sh);
  if(sh&&sh.prep){$('#showText').textContent=`Getting ready: ${sh.name}`}else $('#showText').textContent=sh?`Playing ${sh.name}: ${sh.t.toFixed(1)} of ${sh.len.toFixed(1)} s`:'\u00a0';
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

// shows: the list, and the builder (a timeline with a lane per part; the file is the same JSON)
let shows=[];
function esc(t){return String(t).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]))}
async function loadShows(){try{shows=await (await fetch('/shows')).json()}catch(e){toast('Couldn\'t load shows');return}
  const sel=$('#showSel'),cur=sel.value;
  sel.innerHTML=shows.map(s=>`<option value="${esc(s.name)}">${esc(s.title)}</option>`).join('')||'<option value="">(no shows)</option>';
  if(shows.some(s=>s.name===cur))sel.value=cur;
  $('#showList').innerHTML=shows.map(s=>`<div class="showrow"><div><b>${esc(s.title)}</b><div class="sub">${esc(s.name)} \u00b7 ${s.steps} steps \u00b7 ${(+s.length).toFixed(1)} s</div></div>
    <button class="btn primary" data-play="${esc(s.name)}">Play</button><button class="btn" data-edit="${esc(s.name)}">Edit</button></div>`).join('')||'<div class="sub">No shows yet.</div>';
  $$('[data-play]').forEach(b=>b.onclick=()=>send({cmd:'show',name:b.dataset.play}));
  $$('[data-edit]').forEach(b=>b.onclick=()=>editShow(b.dataset.edit))}
$('#play').onclick=()=>{const n=$('#showSel').value;if(n)send({cmd:'show',name:n})};

const LANES=[['shR',"Right arm"],['elR','Right elbow'],['shL','Left arm'],['elL','Left elbow'],['eyes','Eyes'],['leds','Eye lights'],['snd','Sound & voice'],['all','Everything']];
const LAB=110;   // label column, px
let B={title:'',extra:{},steps:[]},bSel=-1,pps=70,dirty=false,clipSecs={},bFrom=0;
function bFromSet(t){bFrom=t<0.3?0:Math.round(t*10)/10;$('#edPlay').textContent=bFrom?`Save and play from ${bFrom} s`:'Save and play';bDraw()}
const laneOf=s=>s.do==='shoulder'?(s.side==='L'?'shL':'shR'):s.do==='elbow'?(s.side==='L'?'elL':'elR'):s.do==='eyes'?'eyes':s.do==='leds'?'leds':(s.do==='sound'||s.do==='say')?'snd':'all';
function lim(side){const e=st&&st.elbows&&st.elbows[side];return e?[e.min,e.max]:side==='L'?[-690,-120]:[-700,290]}
function dur(s){switch(s.do){
  case 'shoulder':return s.to==='down'||s.to===0||s.to==='home'?3:(s.side==='L'?4.4:3.7);
  case 'elbow':return (s.ms||1000)/1000;
  case 'eyes':return s.sweep!==undefined?0.6:1;
  case 'leds':return 0.6;
  case 'sound':return s.stop?0.5:(clipSecs[s.clip]||1);
  case 'say':return clipSecs[s.clip]||Math.max(0.8,(s.text||'').length*0.075/(s.speed||1));
  case 'home':return 2.5;default:return 0.5}}
function label(s){switch(s.do){
  case 'shoulder':return s.to==='up'||s.to===1?'Up':s.to==='down'||s.to===0?'Down':'To '+s.to;
  case 'elbow':{const [a,b]=lim(s.side),f=(s.pos-a)/(b-a);return f>0.9?'In':f<0.1?'Out':Math.round(f*100)+'%'}
  case 'eyes':return s.sweep===true?'Sweep':s.sweep===false?'Stop':s.to<-10?'L'+(-s.to):s.to>10?'R'+s.to:'Mid';
  case 'leds':return {off:'Off',steady:'On',breathe:'Breathe',flicker:'Flicker',stock_flicker:'Strobe'}[s.effect]||s.effect;
  case 'sound':return s.stop?'Stop sound':'\u266a '+(s.clip||'?');
  case 'say':return '\u201c'+(s.text||'...')+'\u201d';
  case 'home':return 'Home';default:return s.do}}
function bEnd(){return B.steps.reduce((m,s)=>Math.max(m,(+s.t||0)+dur(s)),0)}
function markDirty(d=true){dirty=d;$('#bDirty').textContent=d?'(not saved)':''}
function bJson(){const o={name:$('#bTitle').value.trim()||$('#edName').value.trim()||'My show',...B.extra};
  if(!$('#bRest').checked)o.rest=false;else delete o.rest;
  o.steps=[...B.steps].sort((a,b)=>a.t-b.t).map(s=>({...s,t:Math.round(s.t*10)/10}));return o}
function bLoad(obj,name){const {name:title,steps,rest,...extra}=obj||{};B={title:title||'',extra,steps:Array.isArray(steps)?steps.map(s=>({...s,t:+s.t||0})):[]};
  $('#bTitle').value=B.title;$('#edName').value=name||'';$('#bRest').checked=rest!==false;bSel=-1;markDirty(false);bDraw();bEdit()}
function bDraw(){const end=Math.max(bEnd()+4,20),W=Math.ceil(end*pps),tick=pps>=40?1:pps>=20?2:5;
  let h=`<div class="lane ruler"><div class="lab">${bFrom?'from '+bFrom+' s':''}</div><div class="lt" data-lane="ruler" style="width:${W}px">`;
  for(let t=0;t<=end;t+=tick)h+=`<span class="tick" style="left:${t*pps}px">${t}s</span>`;
  h+='</div></div>';
  for(const [id,name] of LANES){h+=`<div class="lane"><div class="lab">${name}</div><div class="lt" data-lane="${id}" style="width:${W}px">`;
    B.steps.forEach((s,i)=>{if(laneOf(s)!==id)return;const w=Math.max(28,dur(s)*pps);
      h+=`<div class="blk ${id}${i===bSel?' sel':''}" data-i="${i}" style="left:${s.t*pps}px;width:${w}px">${esc(label(s))}</div>`});
    h+='</div></div>'}
  h+=`<div class="ph hide" id="ph"></div>`+(bFrom?`<div class="from" style="left:${LAB+bFrom*pps}px"></div>`:'');
  $('#tlIn').innerHTML=h;$('#tlIn').style.width=(W+LAB)+'px';
  if($('#jsonBox').open)$('#edText').value=JSON.stringify(bJson(),null,2)}
// Touch: drag a step to move it (0.1 s steps), tap it to edit; tap an empty spot on a lane to add one there.
let drag=null;
$('#tl').addEventListener('pointerdown',e=>{const blk=e.target.closest('.blk'),tr=e.target.closest('.lt[data-lane]');if(!tr)return;
  drag={blk,tr,x:e.clientX,y:e.clientY,moved:false,t0:blk?B.steps[+blk.dataset.i].t:0,at:Date.now()};
  if(blk)try{blk.setPointerCapture(e.pointerId)}catch(x){}});
$('#tl').addEventListener('pointermove',e=>{if(!drag||!drag.blk)return;const dx=e.clientX-drag.x;if(Math.abs(dx)>6)drag.moved=true;if(!drag.moved)return;
  const s=B.steps[+drag.blk.dataset.i];s.t=Math.max(0,Math.round((drag.t0+dx/pps)*10)/10);drag.blk.style.left=s.t*pps+'px'});
$('#tl').addEventListener('pointerup',e=>{const d=drag;drag=null;if(!d)return;
  if(d.blk){const i=+d.blk.dataset.i;if(d.moved){markDirty();bSel=i;bDraw();bEdit()}else{bSel=i;bDraw();bEdit()}return}
  if(Math.abs(e.clientX-d.x)>6||Math.abs(e.clientY-d.y)>6||Date.now()-d.at>700)return;   // that was a scroll
  const r=d.tr.getBoundingClientRect(),t=Math.max(0,Math.round((e.clientX-r.left)/pps*10)/10);
  if(d.tr.dataset.lane==='ruler')bFromSet(t);else bAdd(d.tr.dataset.lane,t)});
$('#tl').addEventListener('pointercancel',()=>{if(drag&&drag.blk&&drag.moved){markDirty();bDraw()}drag=null});
function bAdd(lane,t){const R=lim('R'),L=lim('L'),s=
  lane==='shR'?{do:'shoulder',side:'R',to:'up'}:lane==='shL'?{do:'shoulder',side:'L',to:'up'}:
  lane==='elR'?{do:'elbow',side:'R',pos:R[1],ms:1000}:lane==='elL'?{do:'elbow',side:'L',pos:L[1],ms:1000}:
  lane==='eyes'?{do:'eyes',to:0}:lane==='leds'?{do:'leds',effect:'steady',level:80}:
  lane==='snd'?{do:'say',text:'',voice:'creepy'}:{do:'home'};
  B.steps.push({t,...s});bSel=B.steps.length-1;markDirty();bDraw();bEdit();
  if(s.do==='say')setTimeout(()=>{const x=$('#seText');x&&x.focus()},50)}
function opt(v,cur,label){return `<option value="${esc(v)}"${String(v)===String(cur)?' selected':''}>${esc(label)}</option>`}
// The editor for the selected step. Fields are data-k="key" (data-num for numbers); changing one redraws the timeline.
function bEdit(){const box=$('#stepEd'),s=B.steps[bSel];if(!s){box.classList.add('hide');return}box.classList.remove('hide');
  let f='';
  if(s.do==='shoulder')f=`<div class="row">${['up','down'].map(v=>`<button class="btn${s.to===v?' sel':''}" data-set="to" data-v="${v}">${v==='up'?'Raise':'Lower'}</button>`).join('')}</div>`;
  else if(s.do==='elbow'){const [a,b]=lim(s.side);
    f=`<div class="sub">Position ${s.pos} (out ${a}, in ${b})</div><input type="range" data-k="pos" data-num min="${a}" max="${b}" step="5" value="${s.pos}">
      <div class="row"><label class="sub">Speed</label><select class="btn" data-k="ms" data-num style="flex:1">${[[400,'Fast'],[1000,'Normal'],[2000,'Slow'],[3500,'Very slow']].map(([v,l])=>opt(v,s.ms||1000,l)).join('')}</select></div>`}
  else if(s.do==='eyes'){const mode=s.sweep===true?'sweep':s.sweep===false?'stop':'look';
    f=`<div class="row"><select class="btn" id="seEyeMode" style="flex:1">${opt('look',mode,'Look')}${opt('sweep',mode,'Start sweeping')}${opt('stop',mode,'Stop sweeping')}</select></div>`+
      (mode==='look'?`<div class="sub">Left \u2190 ${s.to||0} \u2192 right</div><input type="range" data-k="to" data-num min="-100" max="100" step="5" value="${s.to||0}">`:'')}
  else if(s.do==='leds')f=`<div class="row"><select class="btn" data-k="effect" style="flex:1">${[['off','Off'],['steady','On'],['breathe','Breathe'],['flicker','Flicker'],['stock_flicker','Strobe']].map(([v,l])=>opt(v,s.effect,l)).join('')}</select></div>
      <div class="sub">Brightness ${s.level??80}%</div><input type="range" data-k="level" data-num min="0" max="100" step="5" value="${s.level??80}">`;
  else if(s.do==='say'||s.do==='sound'){const kind=s.do==='say'?'say':s.stop?'stop':'clip';
    f=`<div class="row"><select class="btn" id="seKind" style="flex:1">${opt('say',kind,'Say something')}${opt('clip',kind,'Play a sound')}${opt('stop',kind,'Stop the sound')}</select></div>`;
    if(kind==='say')f+=`<textarea class="say" id="seText" data-k="text" placeholder="What Freddy says">${esc(s.text||'')}</textarea>
      <div class="row"><select class="btn" data-k="voice" style="flex:1">${['creepy','demon','robot','plain'].map(v=>opt(v,s.voice||'creepy',v[0].toUpperCase()+v.slice(1))).join('')}</select>
      <select class="btn" data-k="speaker" style="flex:1">${Object.keys(NAMES).map(v=>opt(v,s.speaker||'ryan',NAMES[v])).join('')}</select></div>
      <div class="sub">Speed ${Math.round((s.speed||1)*100)}%</div><input type="range" data-k="speed" data-num min="0.5" max="1.3" step="0.05" value="${s.speed||1}">`;
    else if(kind==='clip'){const names=Object.keys(clipSecs).filter(n=>n[0]!=='_');
      if(!names.length&&!bEdit.fetched){bEdit.fetched=true;loadClips().then(()=>{if(B.steps[bSel]===s)bEdit()})}
      f+=`<div class="row"><select class="btn" data-k="clip" style="flex:1">${names.map(n=>opt(n,s.clip,n+' ('+clipSecs[n].toFixed(1)+' s)')).join('')||'<option value="">(add sounds on the Sounds tab)</option>'}</select></div>`;
      if(!s.clip&&names.length)s.clip=names[0]}}
  else f=`<div class="sub">Elbows out, arms down, eyes to the center.</div>`;
  box.innerHTML=`<div class="row" style="align-items:center"><b style="flex:1">${esc(LANES.find(l=>l[0]===laneOf(s))[1])}</b>
      <label class="sub">at</label><input type="number" class="inp" id="seT" min="0" step="0.1" value="${s.t}" style="flex:0 0 90px"><span class="sub">s</span></div>
    ${f}<div class="row"><button class="btn" id="seTry">Try it now</button><button class="btn" id="seDup">Copy</button><button class="btn" id="seDel">Delete</button><button class="btn" id="seDone">Done</button></div>`;
  $('#seT').onchange=()=>{s.t=Math.max(0,Math.round((+$('#seT').value||0)*10)/10);markDirty();bDraw()};
  $$('#stepEd [data-k]').forEach(el=>el.oninput=()=>{const k=el.dataset.k;let v=el.value;if(el.dataset.num!==undefined)v=+v;
    if(k==='speed'&&v===1)delete s.speed;else s[k]=v;if(k==='text'||k==='voice'||k==='speaker'||k==='speed')delete s.clip;
    markDirty();bDraw();   // range labels are updated in place: re-rendering the editor would end a slider drag
    const p=el.previousElementSibling;if(el.type==='range'&&p&&p.classList.contains('sub')){const fmt={
      pos:x=>{const [a,b]=lim(s.side);return `Position ${x} (out ${a}, in ${b})`},to:x=>`Left \u2190 ${x} \u2192 right`,
      level:x=>`Brightness ${x}%`,speed:x=>`Speed ${Math.round(x*100)}%`}[k];if(fmt)p.textContent=fmt(v)}});
  $$('#stepEd [data-set]').forEach(b=>b.onclick=()=>{s[b.dataset.set]=b.dataset.v;markDirty();bDraw();bEdit()});
  const em=$('#seEyeMode');if(em)em.onchange=()=>{delete s.to;delete s.sweep;if(em.value==='look')s.to=0;else s.sweep=em.value==='sweep';markDirty();bDraw();bEdit()};
  const sk=$('#seKind');if(sk)sk.onchange=()=>{const t=s.t;Object.keys(s).forEach(k=>delete s[k]);s.t=t;
    if(sk.value==='say'){s.do='say';s.text='';s.voice='creepy'}else{s.do='sound';if(sk.value==='stop')s.stop=true}markDirty();bDraw();bEdit()};
  $('#seDel').onclick=()=>{B.steps.splice(bSel,1);bSel=-1;markDirty();bDraw();bEdit()};
  $('#seDup').onclick=()=>{const c={...s,t:Math.round((s.t+dur(s)+0.5)*10)/10};B.steps.push(c);bSel=B.steps.length-1;markDirty();bDraw();bEdit()};
  $('#seDone').onclick=()=>{bSel=-1;bDraw();bEdit()};
  $('#seTry').onclick=async()=>{if(s.do==='say'){if(!s.text){toast('Type something first');return}const m=$('#edMsg');
      try{const d=await speak(s.text,s.voice||'creepy',s.speaker||'ryan',x=>m.textContent=x,s.speed||1);await upClip('_say',wavBlob(d,16000,true));send({cmd:'sound',clip:'_say'});m.textContent='\u00a0'}
      catch(e){m.textContent='Couldn\'t: '+(e.message||e)}return}
    const {t,do:cmd,...args}=s;send({cmd,...args})}}
async function clipsForBuilder(){try{const d=await (await fetch('/clips')).json();clipSecs={};d.clips.forEach(c=>clipSecs[c.name]=c.seconds)}catch(e){}}
async function editShow(n){const r=await fetch('/show?name='+encodeURIComponent(n));if(!r.ok){toast('Couldn\'t open '+n);return}
  await clipsForBuilder();let o;try{o=JSON.parse(await r.text())}catch(e){toast(n+' isn\'t valid JSON');return}
  bLoad(o,n);bFromSet(0);$('#edMsg').textContent='\u00a0';$('#builder').scrollIntoView({behavior:'smooth'})}
async function saveShow(){const n=$('#edName').value.trim(),m=$('#edMsg');
  if(!/^[a-z0-9_-]{1,24}$/.test(n)){m.textContent='File name: 1 to 24 of a-z, 0-9, _ and -';$('#edName').focus();return false}
  if(!B.steps.length){m.textContent='Add a step first: tap a lane';return false}
  const obj=bJson(),blank=obj.steps.find(s=>s.do==='say'&&!(s.text||'').trim());if(blank){m.textContent=`The "say" at ${blank.t} s has no words`;return false}
  try{await renderSays(obj,x=>m.textContent=x)}catch(e){m.textContent='Not saved: '+(e.message||e);return false}
  B.steps=obj.steps;   // with the clips the say steps now point at
  const r=await fetch('/show?name='+encodeURIComponent(n),{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(obj,null,2)});
  const msg=await r.text();m.textContent=r.ok?'Saved':'Not saved: '+msg;
  if(r.ok){markDirty(false);await clipsForBuilder();bSel=-1;bDraw();bEdit();loadShows()}return r.ok}
$('#edSave').onclick=saveShow;
$('#edPlay').onclick=async()=>{if(await saveShow())send({cmd:'show',name:$('#edName').value.trim(),from:bFrom})};
$('#edDelete').onclick=async()=>{const n=$('#edName').value.trim();if(!n||!confirm('Delete the show '+n+'?'))return;
  const r=await fetch('/show?name='+encodeURIComponent(n),{method:'DELETE'});$('#edMsg').textContent=r.ok?'Deleted':await r.text();
  if(r.ok)bLoad({},'');loadShows()};
$('#newShow').onclick=async()=>{if(dirty&&!confirm('Drop the unsaved changes?'))return;await clipsForBuilder();bLoad({},'');
  $('#edMsg').textContent='Name it, then tap the lanes to add steps';$('#bTitle').focus()};
$('#bApply').onclick=()=>{try{bLoad(JSON.parse($('#edText').value),$('#edName').value);markDirty()}catch(e){$('#edMsg').textContent='Not valid JSON: '+e.message}};
$('#jsonBox').addEventListener('toggle',()=>{if($('#jsonBox').open)$('#edText').value=JSON.stringify(bJson(),null,2)});
$('#bTitle').oninput=()=>markDirty();$('#bRest').onchange=()=>markDirty();
$('#bZoomIn').onclick=()=>{pps=Math.min(200,pps*1.5);bDraw()};$('#bZoomOut').onclick=()=>{pps=Math.max(15,pps/1.5);bDraw()};
// The playhead follows a show of this name playing on Freddy (state updates every ~0.1 s, smoothed in between).
let phT=null,phAt=0,phPrep=false;
function bShowState(sh){const mine=sh&&sh.name===$('#edName').value.trim();
  if(mine&&sh.prep&&!phPrep)$('#edMsg').textContent='Getting Freddy into position...';
  if(mine&&!sh.prep&&phPrep)$('#edMsg').textContent='Playing';
  phPrep=!!(mine&&sh.prep);if(mine){phT=sh.t;phAt=performance.now()}else phT=null}
(function phLoop(){const ph=$('#ph');if(ph){if(phT==null)ph.classList.add('hide');else{const t=phT+(phPrep?0:Math.min(0.6,(performance.now()-phAt)/1000));
  ph.classList.remove('hide');ph.style.left=(LAB+t*pps)+'px'}}requestAnimationFrame(phLoop)})();
loadShows();bLoad({},'');

// sounds
$('#vol').oninput=()=>{dragging=$('#vol');$('#volVal').textContent=$('#vol').value+'%'};
$('#vol').onchange=()=>{dragging=null;send({cmd:'volume',level:+$('#vol').value})};
$('#clipPlay').onclick=()=>{const c=$('#clipSel').value;if(c)send({cmd:'sound',clip:c})};
$('#clipStop').onclick=()=>send({cmd:'sound',stop:true});
async function loadClips(){let d;try{d=await (await fetch('/clips')).json()}catch(e){toast('Couldn\'t load sounds');return}
  const sel=$('#clipSel'),cur=sel.value;
  clipSecs={};d.clips.forEach(c=>clipSecs[c.name]=c.seconds);   // the show builder's list too
  d.clips=d.clips.filter(c=>c.name[0]!=='_');   // _say-... are spoken lines made for shows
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
async function toWav(file,normalize,fx){
  const data=await file.arrayBuffer(),AC=window.AudioContext||window.webkitAudioContext,ac=new AC();
  const audio=await new Promise((ok,bad)=>ac.decodeAudioData(data,ok,bad));if(ac.close)ac.close();
  const p=fx&&fx!=='none'?VOICES[fx]:null,rate=16000,len=Math.max(1,Math.ceil((p?audio.duration/p.shift+(p.reverb?1.2:0.1):audio.duration)*rate));
  const OAC=window.OfflineAudioContext||window.webkitOfflineAudioContext,oac=new OAC(1,len,rate);
  const src=oac.createBufferSource();src.buffer=audio;
  if(p){src.playbackRate.value=p.shift;effects(oac,src,p,oac.destination)}else src.connect(oac.destination);   // the same effects as the voices
  src.start(0);
  const out=await new Promise(ok=>{oac.oncomplete=e=>ok(e.renderedBuffer);const p=oac.startRendering();if(p&&p.then)p.then(ok)});
  return {blob:wavBlob(out.getChannelData(0),rate,normalize),seconds:len/rate}}
function wavBlob(d,rate,normalize){const len=d.length;let peak=0;for(let i=0;i<len;i++)peak=Math.max(peak,Math.abs(d[i]));
  const g=normalize&&peak>0.001?0.95/peak:1,buf=new ArrayBuffer(44+len*2),v=new DataView(buf);
  const str=(o,t)=>{for(let i=0;i<t.length;i++)v.setUint8(o+i,t.charCodeAt(i))};
  str(0,'RIFF');v.setUint32(4,36+len*2,true);str(8,'WAVE');str(12,'fmt ');v.setUint32(16,16,true);v.setUint16(20,1,true);v.setUint16(22,1,true);
  v.setUint32(24,rate,true);v.setUint32(28,rate*2,true);v.setUint16(32,2,true);v.setUint16(34,16,true);str(36,'data');v.setUint32(40,len*2,true);
  for(let i=0;i<len;i++)v.setInt16(44+i*2,Math.round(Math.max(-1,Math.min(1,d[i]*g))*32767),true);
  return new Blob([buf],{type:'audio/wav'})}
$('#clipUp').onclick=async()=>{const f=$('#clipFile').files[0],n=$('#clipName').value.trim(),msg=$('#clipMsg');
  if(!f){msg.textContent='Pick a file first';return}
  if(!/^[a-z0-9_-]{1,24}$/.test(n)){msg.textContent='Name: 1 to 24 of a-z, 0-9, _ and -';return}
  msg.textContent='Converting...';let w;
  try{w=await toWav(f,$('#clipNorm').checked,$('#clipFx').value)}catch(e){msg.textContent='This browser can\'t read that file ('+(e&&e.message||e)+')';return}
  msg.textContent=`Uploading ${w.seconds.toFixed(1)} s...`;
  const x=new XMLHttpRequest();x.open('POST','/clip?name='+encodeURIComponent(n));x.setRequestHeader('Content-Type','audio/wav');
  x.upload.onprogress=e=>{if(e.lengthComputable)$('#clipBar').style.width=(100*e.loaded/e.total)+'%'};
  x.onload=()=>{msg.textContent=x.status===200?`Added "${n}" (${w.seconds.toFixed(1)} s)`:'Not saved: '+x.responseText;$('#clipBar').style.width='0';
    if(x.status===200){$('#clipFile').value='';$('#clipName').value='';loadClips()}};
  x.onerror=()=>{msg.textContent='Upload failed'};x.send(w.blob)};
loadClips();

// voice: eSpeak-NG (WebAssembly, served by Freddy) plus WebAudio effects
const VOICES={
  creepy:{v:'en-us+Mr serious',rate:125,pitch:20,shift:0.85,reverb:0.35,dist:0,ring:0,lp:3800},
  demon:{v:'en-us+Demonic',rate:145,pitch:15,shift:0.7,reverb:0.18,dist:12,ring:0,lp:3400},
  robot:{v:'en-us+UniRobot',rate:155,pitch:45,shift:1,reverb:0.1,dist:0,ring:55,lp:6000},
  plain:{v:'en-us',rate:160,pitch:50,shift:1,reverb:0,dist:0,ring:0,lp:7600}};
let voice='creepy',espeakW=null;
const AC=window.AudioContext||window.webkitAudioContext,OAC=window.OfflineAudioContext||window.webkitOfflineAudioContext;
$$('[data-voice]').forEach(b=>b.onclick=()=>{voice=b.dataset.voice;$$('[data-voice]').forEach(x=>x.classList.toggle('sel',x===b))});
async function espeak(){if(!espeakW){const M=(await import('/espeak-ng.js')).default,m=await M();espeakW=new m.eSpeakNGWorker()}return espeakW}
function hash8(t){let h=0x811c9dc5;for(let i=0;i<t.length;i++){h^=t.charCodeAt(i);h=Math.imul(h,0x01000193)>>>0}return h.toString(16).padStart(8,'0')}
function distCurve(k){const n=2048,c=new Float32Array(n);for(let i=0;i<n;i++){const x=i*2/n-1;c[i]=(1+k)*x/(1+k*Math.abs(x))}return c}
function impulse(ctx,secs){const n=Math.floor(ctx.sampleRate*secs),b=ctx.createBuffer(1,n,ctx.sampleRate),d=b.getChannelData(0);
  for(let i=0;i<n;i++)d[i]=(Math.random()*2-1)*Math.pow(1-i/n,3);return b}
function effects(ctx,input,p,out){   // input -> [ring] -> [distortion] -> lowpass -> out (dry) + reverb (wet)
  let n=input;
  if(p.ring){const g=ctx.createGain();g.gain.value=0;const o=ctx.createOscillator();o.frequency.value=p.ring;o.connect(g.gain);o.start();n.connect(g);n=g}
  if(p.dist){const w=ctx.createWaveShaper();w.curve=distCurve(p.dist);w.oversample='2x';n.connect(w);n=w}
  const lp=ctx.createBiquadFilter();lp.type='lowpass';lp.frequency.value=Math.min(p.lp,ctx.sampleRate*0.45);n.connect(lp);
  const hp=ctx.createBiquadFilter();hp.type='highpass';hp.frequency.value=90;lp.connect(hp);hp.connect(out);   // no rumble or DC: the speaker can't use it
  if(p.reverb&&ctx.createConvolver){const cv=ctx.createConvolver();cv.buffer=impulse(ctx,2);const wet=ctx.createGain();wet.gain.value=p.reverb;hp.connect(cv);cv.connect(wet);wet.connect(out)}
}
// Piper: natural neural voices (onnxruntime-web from a CDN, voice models from Hugging Face), downloaded once
// per voice (about 63 MB) and kept in IndexedDB. eSpeak supplies the phonemes, as in Piper itself.
const ORT='https://cdn.jsdelivr.net/npm/onnxruntime-web@1.20.1/dist/',PIPER='https://huggingface.co/rhasspy/piper-voices/resolve/main/';
const MODELS={ryan:'en_US-ryan-medium',joe:'en_US-joe-medium',norman:'en_US-norman-medium',alan:'en_GB-alan-medium',northern:'en_GB-northern_english_male-medium'};
const NAMES={ryan:'Ryan',joe:'Joe',norman:'Norman',alan:'Alan',northern:'Northern English',espeak:'Classic robot'};
let model='ryan';try{model=localStorage.getItem('freddyModel')||'ryan'}catch(e){}
if(!MODELS[model]&&model!=='espeak')model='ryan';$('#sayModel').value=model;
$('#sayModel').onchange=()=>{model=$('#sayModel').value;try{localStorage.setItem('freddyModel',model)}catch(e){}
  $('#sayMsg').textContent=model==='espeak'?'\u00a0':`${NAMES[model]} downloads once (about 63 MB) the first time it speaks.`};
let speed=1;try{speed=+localStorage.getItem('freddySpeed')||1}catch(e){}
const showSpeed=()=>$('#speedVal').textContent=Math.round(speed*100)+'%'+(speed<0.95?' (slower)':speed>1.05?' (faster)':'');
$('#speed').value=speed;showSpeed();
$('#speed').oninput=()=>{speed=+$('#speed').value;showSpeed();try{localStorage.setItem('freddySpeed',speed)}catch(e){}};
const sessions={};let ortP=null;
function idb(){return new Promise((ok,bad)=>{const r=indexedDB.open('freddy-voices',1);r.onupgradeneeded=()=>r.result.createObjectStore('files');r.onsuccess=()=>ok(r.result);r.onerror=()=>bad(r.error)})}
async function idbGet(k){try{const db=await idb();return await new Promise(ok=>{const q=db.transaction('files').objectStore('files').get(k);q.onsuccess=()=>ok(q.result);q.onerror=()=>ok(null)})}catch(e){return null}}
async function idbPut(k,v){try{const db=await idb();await new Promise(ok=>{const t=db.transaction('files','readwrite');t.objectStore('files').put(v,k);t.oncomplete=ok;t.onerror=ok})}catch(e){}}
async function download(url,onp){const r=await fetch(url);if(!r.ok)throw new Error('download failed ('+r.status+')');
  const total=+r.headers.get('content-length')||0;if(!r.body||!total)return await r.arrayBuffer();
  const rd=r.body.getReader(),buf=new Uint8Array(total);let got=0;
  for(;;){const {done,value}=await rd.read();if(done)break;buf.set(value,got);got+=value.length;onp&&onp(got/total)}
  return buf.buffer}
async function piper(key,say){if(sessions[key])return sessions[key];const id=MODELS[key],[lang,name,q]=id.split('-');
  const url=`${PIPER}${lang.split('_')[0]}/${lang}/${name}/${q}/${id}`;
  let cfg=await idbGet(id+'.json'),onnx=await idbGet(id);
  if(!cfg||!onnx){say(`Downloading ${NAMES[key]}'s voice (first time only)...`);
    cfg=await (await fetch(url+'.onnx.json')).json();
    onnx=await download(url+'.onnx',f=>say(`Downloading ${NAMES[key]}'s voice (first time only): ${Math.round(f*100)}%`));
    await idbPut(id,onnx);await idbPut(id+'.json',cfg)}
  say('Warming up the voice...');
  if(!ortP)ortP=import(ORT+'ort.wasm.min.mjs').then(o=>{o.env.wasm.wasmPaths=ORT;o.env.wasm.numThreads=1;return o});
  const ort=await ortP,sess=await ort.InferenceSession.create(onnx,{executionProviders:['wasm']});
  return sessions[key]={ort,sess,cfg}}
// eSpeak IPA, one line per clause; the clause's punctuation comes from the text. Grouped into sentences like Piper does.
async function phonemes(text){const w=await espeak();w.set_voice('en-us');
  const lines=w.synthesize_ipa(text).ipa.split('\n').map(l=>l.replace(/_/g,'')).filter(l=>l.trim()),terms=text.match(/[.,;:!?]/g)||[];
  const out=[];let cur='';lines.forEach((l,i)=>{const t=terms[i]||'';cur+=l+t;if(t&&'.!?'.includes(t)){out.push(cur);cur=''}else cur+=' '});
  if(cur.trim())out.push(cur.trim());return out}
async function raw(text,p,key,say,spd){   // -> {data: Float32Array, rate}
  if(key==='espeak'){const w=await espeak();
    w.set_voice(p.v);w.set_rate(Math.max(80,Math.round(p.rate*spd/p.shift)));w.set_pitch(p.pitch);   // faster, then slowed back down by the pitch shift
    const chunks=[];w.synthesize(text,s=>{if(s&&s.length)chunks.push(s)});
    const n=chunks.reduce((a,c)=>a+c.length,0),d=new Float32Array(n);let k=0;for(const c of chunks)for(let i=0;i<c.length;i++)d[k++]=c[i]/32768;
    return {data:d,rate:w.get_samplerate()}}
  // length_scale stretches speech less than in proportion (x2 gives about x1.55), hence the power
  const {ort,sess,cfg}=await piper(key,say),map=cfg.phoneme_id_map,inf=cfg.inference||{},sr=cfg.audio.sample_rate,parts=[];
  say('Speaking...');
  for(const s of await phonemes(text)){const ids=[...map['^'],...map['_']];
    for(const ch of s.normalize('NFD'))if(map[ch])ids.push(...map[ch],...map['_']);
    ids.push(...map['$']);
    const r=await sess.run({input:new ort.Tensor('int64',BigInt64Array.from(ids,BigInt),[1,ids.length]),
      input_lengths:new ort.Tensor('int64',BigInt64Array.from([BigInt(ids.length)]),[1]),
      scales:new ort.Tensor('float32',Float32Array.from([inf.noise_scale??0.667,(inf.length_scale??1)*p.shift*Math.pow(spd,-1.5),inf.noise_w??0.8]),[3])});   // spoken faster, slowed back by the pitch shift
    parts.push(r.output.data,new Float32Array(Math.round(sr*0.15)))}
  const n=parts.reduce((a,c)=>a+c.length,0),d=new Float32Array(n);let k=0;for(const c of parts){d.set(c,k);k+=c.length}
  return {data:d,rate:sr}}
// Text -> Float32 samples at 16 kHz, through the voice's effects.
async function speak(text,key,mdl=model,say=()=>{},spd=speed){const p=VOICES[key];
  // "..." (or "\u2026") is a dramatic pause: each piece is spoken separately with half a second between.
  const segs=text.split(/\s*(?:\.{3,}|\u2026)+\s*/).filter(x=>x.trim()),parts=[];let sr=16000;
  for(let i=0;i<segs.length;i++){const r=await raw(segs[i],p,mdl,say,spd);sr=r.rate;if(i)parts.push(new Float32Array(Math.round(sr*0.5)));parts.push(r.data)}
  const n=parts.reduce((a,c)=>a+c.length,0),d0=new Float32Array(n);{let k=0;for(const c of parts){d0.set(c,k);k+=c.length}}
  if(!n)throw new Error('nothing to say');
  const rate=16000,len=Math.ceil((n/sr/p.shift+(p.reverb?1.2:0.1))*rate),oac=new OAC(1,len,rate);
  const b=oac.createBuffer(1,n,sr);b.getChannelData(0).set(d0);
  const src=oac.createBufferSource();src.buffer=b;src.playbackRate.value=p.shift;effects(oac,src,p,oac.destination);src.start(0);
  const out=await new Promise(ok=>{oac.oncomplete=e=>ok(e.renderedBuffer);const r=oac.startRendering();if(r&&r.then)r.then(ok)});
  return out.getChannelData(0)}
async function upClip(name,blob){const r=await fetch('/clip?name='+encodeURIComponent(name),{method:'POST',headers:{'Content-Type':'audio/wav'},body:blob});
  if(!r.ok)throw new Error(await r.text());}
function sayText(){const t=$('#sayText').value.trim();if(!t){$('#sayMsg').textContent='Type something first';return null}return t}
$('#sayGo').onclick=async()=>{const t=sayText();if(!t)return;const m=$('#sayMsg');
  try{m.textContent='Making the voice...';const d=await speak(t,voice,model,x=>m.textContent=x);m.textContent='Sending...';
    await upClip('_say',wavBlob(d,16000,true));send({cmd:'sound',clip:'_say'});m.textContent='\u00a0'}catch(e){m.textContent='Couldn\'t: '+(e.message||e)}};
$('#sayHear').onclick=async()=>{const t=sayText();if(!t)return;const ac=new AC();   // made inside the tap, for iOS
  try{const d=await speak(t,voice,model,x=>$('#sayMsg').textContent=x),b=ac.createBuffer(1,d.length,16000);b.getChannelData(0).set(d);let pk=0;for(const x of d)pk=Math.max(pk,Math.abs(x));
    const s=ac.createBufferSource(),g=ac.createGain();g.gain.value=pk>0.001?0.95/pk:1;s.buffer=b;s.connect(g);g.connect(ac.destination);s.onended=()=>ac.close();s.start();$('#sayMsg').textContent='\u00a0'}
  catch(e){$('#sayMsg').textContent='Couldn\'t: '+(e.message||e)}};
$('#saySave').onclick=async()=>{const t=sayText();if(!t)return;const n=$('#sayName').value.trim(),m=$('#sayMsg');
  if(!/^[a-z0-9-][a-z0-9_-]{0,23}$/.test(n)){m.textContent='Name: 1 to 24 of a-z, 0-9, _ and -';return}
  try{m.textContent='Making the voice...';await upClip(n,wavBlob(await speak(t,voice,model,x=>m.textContent=x),16000,true));m.textContent=`Saved as "${n}"`;$('#sayName').value='';loadClips()}
  catch(e){m.textContent='Couldn\'t: '+(e.message||e)}};
// Shows: "say" steps become clips named from their text and voice, made when the show is saved.
async function renderSays(obj,msg){const steps=Array.isArray(obj.steps)?obj.steps:[],says=steps.filter(s=>s&&s.do==='say');
  if(!says.length)return false;
  const have=new Set((await (await fetch('/clips')).json()).clips.map(c=>c.name));let changed=false;
  for(const s of says){if(typeof s.text!=='string'||!s.text.trim())throw new Error('a say step needs "text"');
    const v=s.voice||'creepy';if(!VOICES[v])throw new Error(`unknown voice "${v}" (creepy, demon, robot, plain)`);
    const mdl=s.speaker||'ryan';if(!MODELS[mdl]&&mdl!=='espeak')throw new Error(`unknown speaker "${mdl}" (${Object.keys(NAMES).join(', ')})`);
    const spd=s.speed==null?1:+s.speed;if(!(spd>=0.5&&spd<=1.5))throw new Error('"speed" is 0.5 to 1.5 (1 = normal, lower = slower)');
    const name='_say-'+hash8(mdl+'|'+v+'|'+(spd===1?'':spd+'|')+s.text);if(s.clip!==name){s.clip=name;changed=true}
    if(!have.has(name)){msg('Speaking: '+s.text);await upClip(name,wavBlob(await speak(s.text,v,mdl,msg,spd),16000,true));have.add(name)}}
  return changed}

// Talk as Freddy: only over HTTPS (browsers only give the microphone to secure pages).
if(window.isSecureContext&&navigator.mediaDevices&&navigator.mediaDevices.getUserMedia)$('#talkCard').classList.remove('hide');
class Shifter{   // granular pitch shift: two crossfaded taps sweeping a short delay line
  constructor(rate,ratio){this.N=Math.round(rate*0.04);this.b=new Float32Array(this.N*2+4);this.w=0;this.ph=0;this.r=ratio}
  run(x,y){const b=this.b,L=b.length,N=this.N,r=this.r;
    for(let i=0;i<x.length;i++){b[this.w]=x[i];let s=0;
      for(let o=0;o<2;o++){const d=(this.ph+o*N/2)%N,g=Math.sin(Math.PI*d/N)**2;let p=this.w-d-1;if(p<0)p+=L;const p0=Math.floor(p),f=p-p0;s+=g*(b[p0]*(1-f)+b[(p0+1)%L]*f)}
      y[i]=s;this.ph+=1-r;if(this.ph>=N)this.ph-=N;if(this.ph<0)this.ph+=N;this.w=(this.w+1)%L}}}
let talk=null;
async function talkStart(){const ac=new AC(),m=$('#talkMsg');
  let mic;try{mic=await navigator.mediaDevices.getUserMedia({audio:{echoCancellation:true,noiseSuppression:true,autoGainControl:true}})}
  catch(e){ac.close();m.textContent='No microphone: '+(e.message||e);return}
  const p=VOICES[voice],src=ac.createMediaStreamSource(mic),mix=ac.createGain(),proc=ac.createScriptProcessor(2048,1,1),mute=ac.createGain();
  mute.gain.value=0;effects(ac,src,{...p,reverb:0},mix);mix.connect(proc);proc.connect(mute);mute.connect(ac.destination);
  const sh=new Shifter(ac.sampleRate,p.shift),step=ac.sampleRate/16000,tmp=new Float32Array(2048);let pos=0;
  proc.onaudioprocess=e=>{const x=e.inputBuffer.getChannelData(0);if(p.shift!==1)sh.run(x,tmp);else tmp.set(x);
    let pk=0;for(const v of tmp)pk=Math.max(pk,Math.abs(v));$('#talkLevel').style.width=Math.min(100,pk*140)+'%';
    const out=[];for(;pos<tmp.length;pos+=step){const i=Math.floor(pos),f=pos-i,b=i+1<tmp.length?tmp[i+1]:tmp[i];   // to 16 kHz (the lowpass already removed what would alias)
      out.push(Math.max(-32768,Math.min(32767,Math.round((tmp[i]*(1-f)+b*f)*2*32767))))}
    pos-=tmp.length;
    if(ws&&ws.readyState===1&&out.length)ws.send(new Int16Array(out).buffer)};
  send({cmd:'stream',rate:16000,buffer_ms:200});
  talk={ac,mic};$('#talk').textContent='Stop talking';m.textContent='Talking: '+voice}
function talkStop(){if(!talk)return;send({cmd:'stream_end'});talk.mic.getTracks().forEach(t=>t.stop());talk.ac.close();talk=null;
  $('#talk').textContent='Start talking';$('#talkLevel').style.width='0';$('#talkMsg').textContent='\u00a0'}
$('#talk').onclick=()=>talk?talkStop():talkStart();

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
