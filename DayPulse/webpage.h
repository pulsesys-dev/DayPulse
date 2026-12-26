// Generated from tools/webpage.html by tools/gen_web.py
#pragma once
#include <pgmspace.h>
static const char WEBPAGE[] PROGMEM = R"=====(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>DayPulse</title>
<style>
:root{--bg:#0b0e13;--card:#171c25;--line:#262d3a;--txt:#eceff4;--mut:#8893a3;--acc:#00c4aa;--hol:#f05460;--sch:#5c8eff;--amb:#ffb020}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--txt);font:15px/1.45 system-ui,-apple-system,Segoe UI,Roboto,sans-serif}
main{max-width:720px;margin:auto;padding:18px}
h1{font-size:26px;margin:4px 0 2px}h1 span{color:var(--acc)}.sub{color:var(--mut);margin-bottom:16px}
section{background:var(--card);border-radius:14px;padding:16px 18px;margin:12px 0}
h2{font-size:13px;letter-spacing:.12em;text-transform:uppercase;color:var(--mut);margin:0 0 12px}
label{display:block;margin:10px 0 4px;color:var(--mut);font-size:13px}
input,select{width:100%;padding:10px 12px;border-radius:10px;border:1px solid var(--line);background:#0f131a;color:var(--txt);font:inherit}
input[type=checkbox]{width:auto;margin-right:8px;transform:scale(1.2)}.chk{display:flex;align-items:center;color:var(--txt);font-size:15px}
input[type=range]{padding:0}
.row{display:grid;grid-template-columns:1fr 1fr;gap:12px}.row3{display:grid;grid-template-columns:1fr 1fr 1fr;gap:12px}
button{background:var(--acc);color:#04211c;border:0;border-radius:10px;padding:10px 16px;font:600 15px system-ui;cursor:pointer;margin:12px 8px 0 0}
button.sec{background:var(--line);color:var(--txt)}button:disabled{opacity:.5}
.kv{display:grid;grid-template-columns:140px 1fr;gap:4px 12px}.kv div:nth-child(odd){color:var(--mut)}
.err{color:var(--hol)}.ok{color:var(--acc)}.muted{color:var(--mut);font-size:13px}
.big{font-size:20px;font-weight:600}.pill{display:inline-block;padding:2px 9px;border-radius:99px;background:var(--line);margin:2px 4px 2px 0;font-size:13px}
details summary{cursor:pointer;color:var(--mut);margin-top:10px}ul.l{margin:6px 0 0;padding-left:18px;color:var(--mut);font-size:13px}
#toast{position:fixed;left:50%;bottom:20px;transform:translateX(-50%);background:#30384a;padding:10px 18px;border-radius:99px;display:none}
.prog{height:8px;background:var(--line);border-radius:4px;overflow:hidden;margin-top:10px}.prog i{display:block;height:100%;width:0;background:var(--acc)}
#nets div{padding:8px 10px;border-radius:8px;cursor:pointer}#nets div:hover{background:var(--line)}
</style></head><body><main>
<h1>Day<span>Pulse</span></h1><div class="sub" id="sub">Bins, public holidays and school terms</div>

<section id="wifiSec" hidden><h2>Wi-Fi</h2>
<div class="muted" id="wifiNote">Pick your Wi-Fi network. DayPulse needs 2.4 GHz.</div>
<button class="sec" onclick="scan()">Scan for networks</button><div id="nets"></div>
<label>Network name</label><input id="ssid" autocomplete="off">
<label>Password</label><input id="pass" type="password">
<button onclick="saveWifi()">Connect</button><div id="wifiMsg" class="muted"></div></section>

<section><h2>Status</h2><div class="kv" id="status"></div>
<button onclick="post('/api/sync').then(()=>toast('Syncing...'))">Sync now</button>
<button class="sec" onclick="binAct('tap')">Bins out / in</button><button class="sec" onclick="binAct('undo')">Undo</button>
<details><summary>Sync diagnostics</summary><div class="muted">What DayPulse got from each page on the last sync. If a sync fails, download the page and send it to whoever's helping you.</div><div id="diag"></div></details></section>

<section><h2>Timer</h2>
<div class="big" id="tmShow">-</div>
<button class="sec" onclick="tmr('start',60)">1 min</button><button class="sec" onclick="tmr('start',300)">5 min</button><button class="sec" onclick="tmr('start',600)">10 min</button><button class="sec" onclick="tmr('start',900)">15 min</button><button class="sec" onclick="tmr('start',1800)">30 min</button><button class="sec" onclick="tmr('start',3600)">1 hour</button>
<div class="row" style="margin-top:8px"><div><label>Custom (minutes)</label><input id="tmMin" type="number" min="1" max="1439" value="20"></div><div style="display:flex;align-items:flex-end"><button onclick="tmr('start',Math.round(+$('tmMin').value*60))">Start</button></div></div>
<button class="sec" onclick="tmr(st.timer&&st.timer.running?'pause':'resume')" id="tmPause">Pause</button><button class="sec" onclick="tmr('reset')">Reset</button><button id="tmStop" onclick="tmr('stop')" hidden>Stop alarm</button>
<div class="row"><div><label>Tune</label><select id="tune"><option value="0">Chime</option><option value="1">Westminster</option><option value="2">Ode to Joy</option><option value="3">Arcade</option><option value="4">Beeps</option></select></div>
<div><label>Volume <span id="volumeV"></span></label><input id="volume" type="range" min="0" max="100" step="5"></div></div>
<label class="chk"><input type="checkbox" id="binChime">Play a chime when bin night starts</label>
<button onclick="save()">Save</button><button class="sec" onclick="save();setTimeout(()=>tmr('preview'),400)">Play tune</button>
<div class="muted">Sound needs a small speaker (4-8 &Omega;) plugged into the board's 2-pin speaker socket.</div></section>

<section><h2>Bins</h2>
<label>Where do bin days come from?</label>
<select id="binSrc" onchange="srcVis()"><option value="0">City of Gold Coast (automatic)</option><option value="1">Manual: I'll enter my days</option></select>
<div id="gc"><label>Your street address</label><input id="addr" placeholder="e.g. 50 Millaroo Dr Helensvale">
<div class="muted" id="matched"></div></div>
<div id="man" hidden><div class="row"><div><label>Collection day</label><select id="manualWd"></select></div>
<div><label>A recycling (yellow) collection date</label><input id="manualRecycle" type="date"></div></div>
<label>A green bin collection date (blank = the weeks in between)</label><input id="manualGreen" type="date"></div>
<label class="chk"><input type="checkbox" id="hasGreen">I have a green bin</label>
<div class="row"><div><label>Bin night starts (the evening before)</label><input id="binNight" type="time"></div>
<div><label>Bring-in reminder from (collection day)</label><input id="bringInMin" type="time"></div></div>
<label class="chk"><input type="checkbox" id="bringIn">Remind me to bring the bins in</label>
<label>Message style</label><select id="style"><option value="0">Classic (no jokes)</option><option value="1">Funny</option><option value="2">Vulgar (swears at you - not for the kids' room)</option></select>
<button onclick="save()">Save</button></section>

<section><h2>Holidays &amp; school</h2>
<label>Show holiday area (as written on the Queensland show holidays page)</label><input id="showRegion" placeholder="Gold Coast">
<label class="chk"><input type="checkbox" id="ekka">Include the Ekka holiday (Brisbane area)</label>
<label class="chk"><input type="checkbox" id="partDays">Include Christmas Eve (6pm to midnight)</label>
<button onclick="save()">Save</button>
<details><summary>Public holidays loaded</summary><ul class="l" id="hols"></ul></details>
<details><summary>School terms loaded</summary><ul class="l" id="terms"></ul></details></section>

<section><h2>Screen</h2>
<label>Orientation</label><select id="rotation"><option value="0">Landscape</option><option value="1">Portrait</option><option value="2">Landscape (flipped)</option><option value="3">Portrait (flipped)</option></select>
<div class="row"><div><label>Brightness <span id="brightV"></span></label><input id="bright" type="range" min="5" max="100"></div>
<div><label>Night brightness <span id="nightBrightV"></span></label><input id="nightBright" type="range" min="0" max="100"></div></div>
<div class="row3"><div><label>Night from (hour)</label><input id="nightFrom" type="number" min="0" max="23"></div>
<div><label>Night until (hour)</label><input id="nightTo" type="number" min="0" max="23"></div>
<div><label>Back to the clock after (seconds, 0 = never)</label><input id="homeAfter" type="number" min="0" max="3600"></div></div>
<label class="chk"><input type="checkbox" id="clock24">24-hour clock</label>
<label class="chk"><input type="checkbox" id="invert">Invert colours (if black shows as white)</label>
<label class="chk"><input type="checkbox" id="mirX">Flip touch left/right</label>
<label class="chk"><input type="checkbox" id="mirY">Flip touch up/down</label>
<button onclick="save()">Save</button><button class="sec" id="calBtn" hidden onclick="post('/api/calibrate').then(()=>toast('Follow the crosses on the screen'))">Calibrate touch</button></section>

<section><h2>Device</h2>
<div class="row"><div><label>Name on the network (name.local)</label><input id="host"></div>
<div><label>Time zone (POSIX)</label><input id="tz" placeholder="AEST-10"></div></div>
<button onclick="save(true)">Save</button><button class="sec" onclick="showWifi()">Change Wi-Fi</button>
<button class="sec" onclick="if(confirm('Restart DayPulse?'))post('/api/reboot')">Restart</button>
<h2 style="margin-top:20px">Updates from GitHub</h2>
<div id="updMsg" class="muted">-</div>
<button id="updInstall" onclick="upd('install');toast('Installing... DayPulse restarts when done')" hidden>Install update</button>
<button class="sec" onclick="upd('check');toast('Checking GitHub...')">Check now</button>
<label class="chk"><input type="checkbox" id="updCheck">Check for updates at start-up and once a day</label>
<button class="sec" onclick="save()">Save</button>
<h2 style="margin-top:20px">Manual firmware update</h2><div class="muted">Pick a DayPulse <b>.bin</b> file (the <i>-app.bin</i> one). Settings are kept.</div>
<input type="file" id="fw" accept=".bin" style="margin-top:8px"><button onclick="upload()">Upload &amp; install</button>
<div class="prog"><i id="bar"></i></div><div class="muted" id="fwMsg"></div></section>
<div class="muted" style="text-align:center;margin:20px 0">DayPulse by Pulse Systems &middot; data from City of Gold Coast, qld.gov.au and education.qld.gov.au</div>
</main><div id="toast"></div>
<script>
const $=id=>document.getElementById(id);let st={};
const WD=["Sunday","Monday","Tuesday","Wednesday","Thursday","Friday","Saturday"];
$("manualWd").innerHTML=WD.map((d,i)=>`<option value="${i}">${d}</option>`).join("");
function toast(t){const e=$("toast");e.textContent=t;e.style.display="block";clearTimeout(e._t);e._t=setTimeout(()=>e.style.display="none",2500)}
function post(u,b){return fetch(u,{method:"POST",headers:{"Content-Type":"application/json"},body:b?JSON.stringify(b):""}).then(r=>r.json().catch(()=>({})))}
const esc=s=>String(s??"").replace(/[&<>"]/g,c=>({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;"}[c]));
const dn2iso=n=>n?new Date(n*864e5).toISOString().slice(0,10):"";const iso2dn=s=>s?Math.round(Date.parse(s+"T00:00:00Z")/864e5):0;
const m2t=m=>String(Math.floor(m/60)).padStart(2,"0")+":"+String(m%60).padStart(2,"0");const t2m=t=>{const[a,b]=(t||"0:0").split(":");return +a*60+ +b};
function srcVis(){const m=$("binSrc").value=="1";$("gc").hidden=m;$("man").hidden=!m}
function showWifi(){$("wifiSec").hidden=false;$("wifiSec").scrollIntoView({behavior:"smooth"})}
let filled=false;
function fill(s){for(const k of["addr","showRegion","host","tz"])$(k).value=s[k]??"";
 for(const k of["hasGreen","bringIn","ekka","partDays","clock24","invert","mirX","mirY","binChime","updCheck"])$(k).checked=!!s[k];
 for(const k of["binSrc","manualWd","rotation","bright","nightBright","nightFrom","nightTo","homeAfter","style","tune","volume"])$(k).value=s[k];
 $("manualRecycle").value=dn2iso(s.manualRecycle);$("manualGreen").value=dn2iso(s.manualGreen);
 $("binNight").value=m2t(s.binNight);$("bringInMin").value=m2t(s.bringInMin);srcVis();rng()}
function rng(){$("brightV").textContent=$("bright").value+"%";$("nightBrightV").textContent=$("nightBright").value+"%";$("volumeV").textContent=$("volume").value+"%"}
$("bright").oninput=$("nightBright").oninput=$("volume").oninput=rng;
function collect(){const o={};for(const k of["addr","showRegion","host","tz"])o[k]=$(k).value.trim();
 for(const k of["hasGreen","bringIn","ekka","partDays","clock24","invert","mirX","mirY","binChime","updCheck"])o[k]=$(k).checked;
 for(const k of["binSrc","manualWd","rotation","bright","nightBright","nightFrom","nightTo","homeAfter","style","tune","volume"])o[k]=+$(k).value;
 o.manualRecycle=iso2dn($("manualRecycle").value);o.manualGreen=iso2dn($("manualGreen").value);
 o.binNight=t2m($("binNight").value);o.bringInMin=t2m($("bringInMin").value);return o}
function save(dev){const o=collect();if(o.binSrc==1&&!o.manualRecycle){toast("Enter a recycling date");return}
 post("/api/settings",o).then(s=>{render(s);toast("Saved")});if(dev)toast("Saved. The new name works after a restart.")}
function tmr(a,s){fetch("/api/timer?a="+a+(s?"&s="+s:""),{method:"POST"}).then(r=>r.json()).then(render)}
const fmtT=t=>t>=3600?`${Math.floor(t/3600)}:${String(Math.floor(t/60)%60).padStart(2,"0")}:${String(t%60).padStart(2,"0")}`:`${Math.floor(t/60)}:${String(t%60).padStart(2,"0")}`;
function upd(a){fetch("/api/update?a="+a,{method:"POST"}).then(r=>r.json()).then(render)}
function binAct(a){fetch("/api/bins?a="+a,{method:"POST"}).then(r=>r.json()).then(render)}
function render(s){st=s;if(!s.s)return;if(!filled){fill(s.s);filled=true}
 $("sub").textContent=`${s.ver} · ${s.touch} touch · ${s.ip||"setup hotspot"}`;
 if(s.setup||!s.wifi)$("wifiSec").hidden=false;$("calBtn").hidden=s.touch!="resistive";
 const e=x=>x?` <span class="err">(${esc(x)})</span>`:"";
 $("status").innerHTML=`<div>Time</div><div>${esc(s.time||"not set yet")}</div>
 <div>Next bins</div><div class="big">${esc(s.nextBin||"-")} ${(s.nextBins||[]).map(b=>`<span class="pill">${esc(b)}</span>`).join("")}</div>
 <div>Next holiday</div><div>${esc(s.nextHol||"-")}</div>
 <div>Bins synced</div><div>${esc(s.binSync)}${e(s.binErr)}</div><div>Holidays synced</div><div>${esc(s.holSync)}${e(s.holErr)}</div>
 <div>Terms synced</div><div>${esc(s.termSync)}${e(s.termErr)}</div><div>Wi-Fi</div><div>${s.wifi?'<span class="ok">connected</span> to '+esc(s.ssid):'<span class="err">not connected</span>'}</div>`+(s.syncing?'<div></div><div class="ok">Syncing...</div>':"");
 $("matched").innerHTML=s.s.matched?`Council match: <b>${esc(s.s.matched)}</b>`:(s.s.addr?"Looking up the address...":"");
 if(s.update){const u=s.update;$("updMsg").innerHTML=u.checking?"Checking GitHub...":u.available?`<span class="ok"><b>${esc(u.latest)}</b> is available</span> (you have ${esc(s.ver)}).`:
  (u.error?`<span class="err">${esc(u.error)}</span>`:(u.latest?`You're up to date (${esc(s.ver)}).`:`Not checked yet.`))+` <span class="muted">From github.com/${esc(u.repo)}</span>`;$("updInstall").hidden=!u.available}
 if(s.timer){const t=s.timer;$("tmShow").innerHTML=t.ringing?'<span class="err">Time\'s up!</span>':(t.running?`${fmtT(t.left)} <span class="muted">running</span>`:t.paused?`${fmtT(t.left)} <span class="muted">paused</span>`:`<span class="muted">Not running (${fmtT(t.set)} set)</span>`);
 $("tmStop").hidden=!t.ringing;$("tmPause").textContent=t.running?"Pause":"Resume";$("tmPause").disabled=!(t.running||t.paused)}
 $("diag").innerHTML=(s.diag||[]).map((d,i)=>`<div style="margin-top:10px"><b>${esc(d.name)}</b><br><span class="muted">${d.code?`HTTP ${d.code} &middot; ${d.kb} KB &middot; ${d.tables} tables, ${d.rows} rows, ${d.lines} lines &middot; ${esc(d.type)}<br>Title: ${esc(d.title||"(none)")}<br>First date line: ${esc(d.sample||"(none)")}`:"Not fetched yet"}</span><br><a style="color:var(--acc)" href="/debug?p=${i}">Download what DayPulse receives</a></div>`).join("");
 $("hols").innerHTML=(s.hols||[]).map(h=>`<li>${esc(h)}</li>`).join("");$("terms").innerHTML=(s.terms||[]).map(h=>`<li>${esc(h)}</li>`).join("")}
function load(){fetch("/api/state").then(r=>r.json()).then(render).catch(()=>{})}
function scan(){$("nets").innerHTML='<div class="muted">Scanning...</div>';fetch("/api/scan").then(r=>r.json()).then(a=>{
 $("nets").innerHTML=a.sort((x,y)=>y.r-x.r).map(n=>`<div onclick="$('ssid').value=this.dataset.s;$('pass').focus()" data-s="${esc(n.s)}">${esc(n.s)} <span class="muted">${n.r} dBm${n.l?" · locked":""}</span></div>`).join("")||'<div class="muted">None found</div>'})}
function saveWifi(){const ssid=$("ssid").value.trim();if(!ssid){toast("Enter the network name");return}
 const o={ssid,pass:$("pass").value,s:collect()};post("/api/wifi",o);
 $("wifiMsg").innerHTML=`Connecting to <b>${esc(ssid)}</b>... When it's connected, join your normal Wi-Fi again and open <b>http://${esc($("host").value||"daypulse")}.local</b> (or the IP address shown on the screen).`}
function upload(){const f=$("fw").files[0];if(!f){toast("Pick a .bin file first");return}
 const x=new XMLHttpRequest();x.open("POST","/update");x.upload.onprogress=e=>{$("bar").style.width=(e.loaded/e.total*100)+"%"};
 x.onload=()=>{$("fwMsg").textContent=x.status==200?"Installed. Restarting...":"Failed: "+x.responseText;if(x.status==200)setTimeout(()=>location.reload(),9000)};
 x.onerror=()=>$("fwMsg").textContent="Upload failed";const fd=new FormData();fd.append("fw",f);x.send(fd);$("fwMsg").textContent="Uploading..."}
load();setInterval(load,3000);
</script></body></html>
)=====";
