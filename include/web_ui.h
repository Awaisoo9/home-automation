#pragma once
#include <Arduino.h>

// ============================================================
//  Both pages live in flash as PROGMEM string literals and are
//  streamed with request->send_P(), so they never occupy heap.
// ============================================================

static const char PORTAL_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en"><head><meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Home Automation Setup</title><style>
*{box-sizing:border-box;margin:0;padding:0}
body{background:#111317;color:#eaeaea;font-family:system-ui,'Segoe UI',sans-serif;padding:20px}
.wrap{max-width:420px;margin:0 auto}
h1{font-size:1.1rem;color:#4f9eff;margin-bottom:4px}
.sub{font-size:.75rem;color:#6b7280;margin-bottom:18px}
.card{background:#1c1f26;border:1px solid #2e3440;border-radius:14px;padding:16px;margin-bottom:14px}
label{display:block;font-size:.75rem;color:#6b7280;margin-bottom:5px}
input{width:100%;background:#0d1014;border:1px solid #2e3440;border-radius:8px;
      padding:10px;color:#eaeaea;font-size:.9rem;margin-bottom:12px}
input:focus{outline:none;border-color:#4f9eff}
button{padding:11px 18px;border:none;border-radius:9px;font-size:.85rem;
       font-weight:700;cursor:pointer;background:#4f9eff;color:#fff;width:100%}
button.alt{background:#23272f;color:#eaeaea;border:1px solid #2e3440;margin-top:8px}
.net{display:flex;justify-content:space-between;align-items:center;padding:10px;
     border-radius:8px;cursor:pointer;border:1px solid #2e3440;margin-bottom:6px;
     background:#23272f;font-size:.85rem}
.net:active{border-color:#4f9eff}
.net .r{font-size:.7rem;color:#6b7280}
.msg{padding:10px;border-radius:8px;font-size:.8rem;margin-bottom:12px;display:none}
.msg.ok{display:block;background:#1a2e1a;color:#2ecc71}
.msg.err{display:block;background:#2e1a1a;color:#e74c3c}
</style></head><body><div class="wrap">
<h1>Home Automation</h1>
<div class="sub">First-time WiFi setup</div>
<div class="msg" id="msg"></div>
<div class="card">
  <label>Available networks <span id="cnt" style="color:#4f9eff"></span></label>
  <div id="list" style="max-height:210px;overflow-y:auto;margin-bottom:10px">Scanning...</div>
  <button class="alt" onclick="scan()">Rescan</button>
</div>
<div class="card">
  <label>Network name (SSID)</label><input id="ssid" autocomplete="off">
  <label>Password</label><input id="pass" type="password" autocomplete="off">
  <button onclick="save()">Save &amp; Connect</button>
</div>
<div class="sub">The device restarts after saving. If the password was wrong,
this setup page comes back automatically.</div>
</div><script>
function show(t,e){var m=document.getElementById('msg');m.textContent=t;m.className='msg '+(e?'err':'ok');}
function bars(r){return r>-55?'excellent':r>-67?'good':r>-78?'fair':'weak';}
async function scan(){
  document.getElementById('list').textContent='Scanning...';
  try{ await fetch('/api/scan'); }catch(e){}
  setTimeout(load,2500);
}
async function load(){
  try{
    var r=await fetch('/api/scan-result'), a=await r.json();
    var l=document.getElementById('list');
    document.getElementById('cnt').textContent=a.length?'('+a.length+')':'';
    if(!a.length){l.textContent='No networks found. Try Rescan.';return;}
    l.innerHTML=a.map(function(n){
      var s=n.s.replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/"/g,'&quot;');
      return '<div class="net" onclick="pick(this.dataset.s)" data-s="'+s+'">'+
             '<span>'+(n.e?'&#128274; ':'')+s+'</span>'+
             '<span class="r">'+bars(n.r)+'</span></div>';
    }).join('');
  }catch(e){ document.getElementById('list').textContent='Scan failed. Try Rescan.'; }
}
function pick(s){document.getElementById('ssid').value=s;document.getElementById('pass').focus();}
async function save(){
  var s=document.getElementById('ssid').value.trim();
  var p=document.getElementById('pass').value;
  if(!s){show('Please choose or type a network name.',true);return;}
  var b=new URLSearchParams({ssid:s,pass:p});
  try{
    var r=await fetch('/api/wifi-save',{method:'POST',body:b});
    if(r.ok){show('Saved. Restarting and connecting to "'+s+'"...',false);}
    else{show('Could not save. Please try again.',true);}
  }catch(e){show('Could not reach the device.',true);}
}
scan();
</script></body></html>)HTML";


static const char INDEX_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en"><head><meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Home Control</title><style>
*{box-sizing:border-box;margin:0;padding:0}
:root{--bg:#111317;--s1:#1c1f26;--s2:#23272f;--bd:#2e3440;--ac:#4f9eff;
      --gn:#2ecc71;--rd:#e74c3c;--or:#f39c12;--pu:#9b59b6;--cy:#1abc9c;
      --tx:#eaeaea;--mu:#6b7280}
body{background:var(--bg);color:var(--tx);font-family:system-ui,'Segoe UI',sans-serif;padding-bottom:30px}
.hd{background:var(--s1);border-bottom:1px solid var(--bd);padding:12px 18px;
    position:sticky;top:0;z-index:50}
.hd h1{font-size:1rem;color:var(--ac)}
.hd p{font-size:.7rem;color:var(--mu);margin-top:2px}
.dot{width:7px;height:7px;border-radius:50%;background:var(--gn);display:inline-block;
     margin-right:5px;animation:bl 1.8s infinite}
.dot.bad{background:var(--rd);animation:none}
@keyframes bl{0%,100%{opacity:1}50%{opacity:.25}}
.tabs{display:flex;gap:3px;padding:10px 14px 0;background:var(--s1);border-bottom:1px solid var(--bd)}
.tab{padding:8px 16px;font-size:.8rem;border-radius:8px 8px 0 0;cursor:pointer;color:var(--mu);
     border:1px solid transparent;border-bottom:none}
.tab.on{background:var(--bg);color:var(--tx);border-color:var(--bd);font-weight:600}
.pg{display:none;padding:16px 14px}.pg.on{display:block}
.wrap{max-width:560px;margin:0 auto}
.stats{display:grid;grid-template-columns:repeat(3,1fr);gap:8px;margin-bottom:14px}
.st{background:var(--s1);border:1px solid var(--bd);border-radius:10px;padding:10px 8px;text-align:center}
.st .v{font-size:1.25rem;font-weight:700}
.st .l{font-size:.62rem;color:var(--mu);margin-top:3px;text-transform:uppercase}
.st.v1 .v{color:var(--ac)}.st.v2 .v{color:var(--or)}.st.v3 .v{color:var(--rd)}
.st.v4 .v{color:var(--gn)}.st.v5 .v{color:var(--pu)}.st.v6 .v{color:var(--cy)}
.st.v7 .v{color:#58c2f0}.st.v8 .v{font-size:1rem}
.sec{font-size:.7rem;font-weight:700;color:var(--mu);text-transform:uppercase;
     letter-spacing:.08em;margin:16px 0 8px}
.pnl{background:var(--s1);border:1px solid var(--bd);border-radius:18px;padding:16px 14px;margin-bottom:14px}
.pnl .cap{font-size:.7rem;color:var(--mu);text-align:center;margin-bottom:12px;text-transform:uppercase}
.grid3{display:grid;grid-template-columns:repeat(3,1fr);gap:10px}
.sw{background:var(--s2);border:1px solid var(--bd);border-radius:14px;padding:12px 6px;
    text-align:center;cursor:pointer;user-select:none;-webkit-tap-highlight-color:transparent}
.sw:active{transform:scale(.94)}
.sw.on{background:#1a2e1a;border-color:var(--gn)}
.sw .i{font-size:1.4rem}
.sw .n{font-size:.68rem;color:var(--mu);margin:5px 0 4px}
.sw .s{font-size:.76rem;font-weight:700;color:var(--mu)}
.sw.on .s{color:var(--gn)}
.sw.ro{cursor:default}
.fd{background:#0a0d0f;border:1px solid #1a1f26;border-radius:12px;padding:12px;
    text-align:center;margin-bottom:14px}
.fd .l{font-size:.65rem;color:var(--mu);text-transform:uppercase}
.fd .v{font-size:1.35rem;font-weight:800;color:var(--cy);margin-top:4px}
.fd .bars{display:flex;justify-content:center;gap:6px;margin-top:8px}
.fd .b{width:24px;height:6px;border-radius:3px;background:#1e2530}
.fd .b.lit{background:var(--cy)}
.fbtn{background:var(--s2);border:1px solid var(--bd);border-radius:14px;padding:13px 8px;
      text-align:center;cursor:pointer;user-select:none}
.fbtn:active{transform:scale(.94)}
.fbtn.on{border-color:var(--cy);background:#0d2a2a}
.fbtn .i{font-size:1.5rem}.fbtn .n{font-size:.78rem;font-weight:700;margin-top:5px}
.fbtn.off{grid-column:1/-1;background:#2a0d0d;border-color:#5a1a1a;margin-top:10px}
.fbtn.off.on{background:#3a1010;border-color:var(--rd)}
.fbtn.off .n{color:var(--rd)}
.frow{margin-bottom:14px}
.frow label{display:block;font-size:.75rem;color:var(--mu);margin-bottom:5px}
.frow .hint{font-size:.66rem;color:#4a5160;margin-top:4px}
.frow input{width:100%;background:#0d1014;border:1px solid var(--bd);border-radius:8px;
            padding:9px 11px;color:var(--tx);font-size:.9rem}
.frow input:focus{outline:none;border-color:var(--ac)}
.btn{padding:9px 18px;border:none;border-radius:9px;cursor:pointer;font-size:.82rem;font-weight:700}
.b1{background:var(--ac);color:#fff}.b2{background:var(--rd);color:#fff}
.b3{background:var(--s2);color:var(--tx);border:1px solid var(--bd)}
.brow{display:flex;gap:8px;flex-wrap:wrap}
.bar{background:var(--s1);border:1px solid var(--bd);border-radius:12px;padding:12px 14px;
     display:flex;justify-content:space-between;align-items:center;margin-bottom:12px}
table{width:100%;border-collapse:collapse;font-size:.76rem}
th{padding:7px 8px;text-align:left;background:var(--s1);border-bottom:2px solid var(--bd);
   color:var(--mu);font-size:.66rem;text-transform:uppercase}
td{padding:7px 8px;border-bottom:1px solid var(--bd)}
.toast{position:fixed;bottom:16px;left:50%;transform:translateX(-50%) translateY(60px);
       background:var(--gn);color:#000;padding:9px 20px;border-radius:20px;font-size:.8rem;
       font-weight:700;opacity:0;transition:.25s;z-index:999;white-space:nowrap}
.toast.show{transform:translateX(-50%) translateY(0);opacity:1}
.toast.err{background:var(--rd);color:#fff}
.warn{background:#2e2410;border:1px solid #5a4a1a;color:var(--or);border-radius:8px;
      padding:9px 11px;font-size:.72rem;margin-bottom:12px;display:none}
</style></head><body>

<div class="hd">
  <h1><span class="dot" id="dot"></span>Home Control</h1>
  <p id="info">Connecting...</p>
</div>

<div class="tabs">
  <div class="tab on" onclick="tab('d',this)">Dashboard</div>
  <div class="tab" onclick="tab('r',this)">Remote</div>
  <div class="tab" onclick="tab('s',this);loadSet()">Settings</div>
  <div class="tab" onclick="tab('l',this);loadLogs()">Logs</div>
</div>

<div id="p-d" class="pg on"><div class="wrap">
  <div class="warn" id="warn-ct">Current transformer looks reversed. Readings are
    still correct &mdash; flip the CT if you want to silence this.</div>
  <div class="stats">
    <div class="st v1"><div class="v" id="dV">--</div><div class="l">Volts</div></div>
    <div class="st v2"><div class="v" id="dA">--</div><div class="l">Amps</div></div>
    <div class="st v3"><div class="v" id="dW">--</div><div class="l">Watts</div></div>
    <div class="st v6"><div class="v" id="dP">--</div><div class="l">Power Factor</div></div>
    <div class="st v4"><div class="v" id="dK">--</div><div class="l">kWh</div></div>
    <div class="st v5"><div class="v" id="dR">--</div><div class="l">Cost Rs</div></div>
    <div class="st v6"><div class="v" id="dT">--</div><div class="l">Temp C</div></div>
    <div class="st v7"><div class="v" id="dH">--</div><div class="l">Humidity %</div></div>
    <div class="st v8"><div class="v" id="dC">--:--</div><div class="l" id="dCl">Time</div></div>
  </div>
  <div class="sec">Switches</div>
  <div class="pnl"><div class="cap">Status</div><div class="grid3" id="g-d"></div></div>
  <div class="sec">Ceiling Fan</div>
  <div class="pnl"><div class="cap">Current speed</div>
    <div style="text-align:center;padding:6px 0">
      <div style="font-size:1.8rem" id="dFi">&#9209;</div>
      <div style="font-weight:700;margin-top:6px;color:var(--cy)" id="dFt">OFF</div>
    </div>
  </div>
</div></div>

<div id="p-r" class="pg"><div class="wrap">
  <div class="sec">Power Switches</div>
  <div class="pnl"><div class="cap">Tap to toggle</div><div class="grid3" id="g-r"></div></div>
  <div class="sec">Fan Remote</div>
  <div class="pnl">
    <div class="fd"><div class="l">Fan Speed</div><div class="v" id="fdv">OFF</div>
      <div class="bars"><div class="b" id="fb0"></div><div class="b" id="fb1"></div>
      <div class="b" id="fb2"></div></div></div>
    <div class="grid3">
      <div class="fbtn" id="fk1" onclick="fan(1)"><div class="i">&#127744;</div><div class="n">Low</div></div>
      <div class="fbtn" id="fk2" onclick="fan(2)"><div class="i">&#128168;</div><div class="n">High</div></div>
      <div class="fbtn" id="fk3" onclick="fan(3)"><div class="i">&#128640;</div><div class="n">Turbo</div></div>
      <div class="fbtn off" id="fk0" onclick="fan(0)"><div class="i">&#9209;</div><div class="n">Fan OFF</div></div>
    </div>
    <div style="font-size:.66rem;color:var(--mu);text-align:center;margin-top:10px">
      Sends a 433MHz code only. Use the Fan Power switch to cut mains.</div>
  </div>
</div></div>

<div id="p-s" class="pg"><div class="wrap">
  <div class="sec">Calibration &amp; Pricing</div>
  <div class="pnl">
    <div class="frow"><label>Electricity price (Rs per kWh)</label>
      <input type="number" id="sp" step="0.5" min="0.5" max="999"></div>
    <div class="frow"><label>Voltage calibration (volts per ADC count)</label>
      <input type="number" id="sv" step="0.0001" min="0.0001" max="5">
      <div class="hint">Measure real mains with a meter, then set
        new value = current value x (real volts / shown volts).</div></div>
    <div class="frow"><label>Current calibration (amps per ADC count)</label>
      <input type="number" id="si" step="0.00001" min="0.00001" max="1">
      <div class="hint">ZMCT103 5A with a 200R burden is about 0.004.
        Calibrate with a known load the same way.</div></div>
    <div class="frow"><label>Timezone (hours from UTC)</label>
      <input type="number" id="sz" step="0.5" min="-12" max="14">
      <div class="hint">Pakistan is 5. Applied after the next reboot.</div></div>
    <button class="btn b1" onclick="saveSet()">Save Settings</button>
  </div>
  <div class="sec">System</div>
  <div class="pnl">
    <div class="frow"><label>IP address</label><input readonly id="sip"></div>
    <div class="frow"><label>WiFi network</label><input readonly id="sss"></div>
    <div class="frow"><label>Signal / free memory</label><input readonly id="ssg"></div>
    <div class="brow">
      <button class="btn b3" onclick="act('/api/energy-reset','Energy counter reset')">Reset kWh</button>
      <button class="btn b3" onclick="act('/api/logs-clear','Log cleared')">Clear Log</button>
      <button class="btn b3" onclick="ask('/api/reboot','Reboot the device?','Rebooting...')">Reboot</button>
      <button class="btn b2" onclick="ask('/api/wifi-reset','Forget WiFi and reopen the setup hotspot?','Restarting in setup mode')">Reset WiFi</button>
    </div>
  </div>
</div></div>

<div id="p-l" class="pg"><div class="wrap">
  <div class="bar">
    <div><div style="font-weight:700;font-size:.88rem">Energy Log</div>
      <div style="font-size:.7rem;color:var(--mu)" id="lc">-- rows</div></div>
    <a href="/api/logs.csv" download="powerlog.csv"><button class="btn b1">Download CSV</button></a>
  </div>
  <div style="overflow-x:auto"><table>
    <thead><tr><th>Timestamp</th><th>kWh</th><th>Rs</th><th>W</th></tr></thead>
    <tbody id="lb"><tr><td colspan="4" style="text-align:center;color:var(--mu)">Loading...</td></tr></tbody>
  </table></div>
</div></div>

<div class="toast" id="toast"></div>
<script>
var LBL=[], REL=[false,false,false,false,false,false], FAN=0;
var ICO=['\u{1F4A1}','\u{1F4A1}','\u{1F4A1}','\u{1F50C}','\u{1F50C}','\u{1F300}'];
var FN=['OFF','Low','High','Turbo'], FI=['\u23F9','\u{1F300}','\u{1F4A8}','\u{1F680}'];
function n(x,d){var v=Number(x);return isFinite(v)?v.toFixed(d):'--';}
function pad(x){return String(Number(x)||0).padStart(2,'0');}

function build(){
  ['d','r'].forEach(function(k){
    var g=document.getElementById('g-'+k), ro=(k==='d');
    g.innerHTML=LBL.map(function(l,i){
      var esc=String(l).replace(/&/g,'&amp;').replace(/</g,'&lt;');
      return '<div class="sw'+(ro?' ro':'')+'" id="sw'+k+i+'"'+
             (ro?'':' onclick="rel('+i+')"')+'><div class="i">'+ICO[i]+
             '</div><div class="n">'+esc+'</div><div class="s">OFF</div></div>';
    }).join('');
  });
}
function paintSw(mask){
  for(var i=0;i<LBL.length;i++){
    var on=!!(mask&(1<<i)); REL[i]=on;
    ['d','r'].forEach(function(k){
      var e=document.getElementById('sw'+k+i); if(!e)return;
      e.className='sw'+(k==='d'?' ro':'')+(on?' on':'');
      e.querySelector('.s').textContent=on?'ON':'OFF';
    });
  }
}
function paintFan(s){
  s=Math.max(0,Math.min(3,Number(s)||0)); FAN=s;
  document.getElementById('dFi').innerHTML=FI[s];
  document.getElementById('dFt').textContent=FN[s];
  document.getElementById('fdv').textContent=FN[s];
  for(var i=0;i<3;i++){
    var b=document.getElementById('fb'+i); if(b)b.className='b'+(i<s?' lit':'');
  }
  for(var j=0;j<4;j++){
    var k=document.getElementById('fk'+j);
    if(k)k.className='fbtn'+(j===0?' off':'')+(j===s?' on':'');
  }
}
async function rel(i){
  var want=!REL[i];
  try{
    var r=await fetch('/api/relay?id='+i+'&state='+(want?1:0),{method:'POST'});
    if(r.ok){toast(LBL[i]+' '+(want?'ON':'OFF'));poll();}else toast('Failed',1);
  }catch(e){toast('No connection',1);}
}
async function fan(s){
  try{
    var r=await fetch('/api/fan?speed='+s,{method:'POST'});
    if(r.ok){paintFan(s);toast('Fan: '+FN[s]);}else toast('Failed',1);
  }catch(e){toast('No connection',1);}
}
async function poll(){
  try{
    var r=await fetch('/api/status'), d=await r.json();
    if(!LBL.length&&d.labels){LBL=d.labels;build();}
    document.getElementById('dV').textContent=n(d.V,0);
    document.getElementById('dA').textContent=n(d.A,2);
    document.getElementById('dW').textContent=n(d.W,0);
    document.getElementById('dP').textContent=n(d.pf,2);
    document.getElementById('dK').textContent=n(d.kwh,3);
    document.getElementById('dR').textContent=n(d.rs,1);
    document.getElementById('dT').textContent=d.dht?n(d.T,0):'--';
    document.getElementById('dH').textContent=d.dht?n(d.H,0):'--';
    document.getElementById('dC').textContent=pad(d.hh)+':'+pad(d.mm);
    document.getElementById('dCl').textContent=d.tok?'Time':'Uptime';
    document.getElementById('warn-ct').style.display=d.ctr?'block':'none';
    document.getElementById('dot').className='dot';
    document.getElementById('info').textContent=
      d.ip+'  |  '+FN[Math.max(0,Math.min(3,d.fan))]+'  |  up '+upt(d.up);
    document.getElementById('sip').value=d.ip;
    document.getElementById('sss').value=d.ssid;
    document.getElementById('ssg').value=(d.rssi?d.rssi+' dBm':'n/a')+
      '   |   '+Math.round(d.heap/1024)+' KB free';
    paintSw(d.r); paintFan(d.fan);
  }catch(e){
    document.getElementById('dot').className='dot bad';
    document.getElementById('info').textContent='Connection lost';
  }
}
function upt(s){s=Number(s)||0;return Math.floor(s/3600)+'h '+Math.floor((s%3600)/60)+'m';}
async function loadSet(){
  try{
    var r=await fetch('/api/settings'), d=await r.json();
    document.getElementById('sp').value=d.price;
    document.getElementById('sv').value=d.vcal;
    document.getElementById('si').value=d.ical;
    document.getElementById('sz').value=d.tz;
  }catch(e){toast('Could not load settings',1);}
}
async function saveSet(){
  var b=new URLSearchParams({price:document.getElementById('sp').value,
    vcal:document.getElementById('sv').value,ical:document.getElementById('si').value,
    tz:document.getElementById('sz').value});
  try{
    var r=await fetch('/api/settings',{method:'POST',body:b});
    var d=await r.json();
    toast(r.ok?'Saved':(d.error||'Save failed'),!r.ok);
  }catch(e){toast('Save failed',1);}
}
async function act(u,m){
  try{var r=await fetch(u,{method:'POST'});toast(r.ok?m:'Failed',!r.ok);
    if(u.indexOf('logs')>=0)loadLogs();poll();}catch(e){toast('Failed',1);}
}
function ask(u,q,m){if(confirm(q))act(u,m);}
async function loadLogs(){
  var b=document.getElementById('lb');
  try{
    var r=await fetch('/api/logs.csv'), t=await r.text();
    var rows=t.trim().split('\n').filter(function(x){return x.length>3;});
    if(rows.length<2){
      b.innerHTML='<tr><td colspan="4" style="text-align:center;color:var(--mu)">No rows yet. One row is written per hour.</td></tr>';
      document.getElementById('lc').textContent='0 rows';return;
    }
    var data=rows.slice(1).reverse().slice(0,200);
    document.getElementById('lc').textContent=(rows.length-1)+' rows';
    b.innerHTML=data.map(function(l){
      var c=l.split(',');
      return '<tr><td>'+(c[0]||'')+'</td><td>'+n(c[1],3)+'</td><td>'+
             n(c[2],1)+'</td><td>'+n(c[5],0)+'</td></tr>';
    }).join('');
  }catch(e){
    b.innerHTML='<tr><td colspan="4" style="text-align:center;color:var(--rd)">Log unavailable</td></tr>';
  }
}
function toast(m,e){
  var t=document.getElementById('toast');t.textContent=m;
  t.className='toast show'+(e?' err':'');
  setTimeout(function(){t.className='toast';},2400);
}
function tab(k,el){
  var ps=document.querySelectorAll('.pg');
  for(var i=0;i<ps.length;i++)ps[i].classList.remove('on');
  var ts=document.querySelectorAll('.tab');
  for(var j=0;j<ts.length;j++)ts[j].classList.remove('on');
  document.getElementById('p-'+k).classList.add('on');el.classList.add('on');
}
poll(); setInterval(poll,2000);
</script></body></html>)HTML";
