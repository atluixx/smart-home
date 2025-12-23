#pragma once
#include <Arduino.h>

const char HTML_PAGE[] PROGMEM = R"rawliteral(
<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<title>Smart Home | Don Orione Fano</title>
<style>
:root{
  --bg:#0b0c10; --card:#12131a; --card2:#161828; --bd:rgba(255,255,255,.08);
  --tx:#f2f2f7; --mut:#a1a1aa; --acc:#4da3ff; --ok:#32d74b; --bad:#ff453a; --rain:#64d2ff;
}
*{box-sizing:border-box, overflow-y: scroll}
body{margin:0;background:var(--bg);color:var(--tx);font-family:-apple-system,BlinkMacSystemFont,Segoe UI,Roboto,Helvetica,Arial}
header{position:sticky;top:0;z-index:10;padding:18px 16px 12px;
  background:linear-gradient(180deg,rgba(11,12,16,.95),rgba(11,12,16,.82));backdrop-filter:blur(14px)}
h1{margin:0;font-size:24px;font-weight:900}
.sub{margin-top:6px;display:inline-flex;gap:8px;align-items:center;padding:6px 10px;border-radius:999px;
  background:rgba(77,163,255,.15);color:var(--acc);font-weight:800;font-size:12px}
main{padding:12px 12px 0}
.tab{display:none} .tab.active{display:block}
.grid{display:grid;grid-template-columns:1fr;gap:12px}
@media(min-width:900px){.grid{grid-template-columns:1fr 1fr}}
.card{background:linear-gradient(180deg,var(--card),var(--card2));border:1px solid var(--bd);
  border-radius:18px;padding:14px;box-shadow:0 10px 30px rgba(0,0,0,.35)}
.row{display:flex;justify-content:space-between;align-items:baseline;gap:10px}
.k{color:var(--mut);font-weight:700;font-size:12px}
.v{font-weight:900;font-size:20px}
.bad{color:var(--bad)} .ok{color:var(--ok)} .rain{color:var(--rain)}
canvas{margin-top:10px;width:100%;height:auto;border-radius:14px;background:rgba(255,255,255,.04)}
.seg{margin-top:10px;display:flex;gap:8px}
.seg button{flex:1;padding:12px;border-radius:14px;border:1px solid var(--bd);background:rgba(255,255,255,.04);color:var(--tx);font-weight:900}
.seg button.active{background:rgba(77,163,255,.18);border-color:rgba(77,163,255,.35);color:var(--acc)}
.btn{width:100%;margin-top:10px;padding:12px;border-radius:16px;border:0;background:rgba(77,163,255,.22);color:var(--acc);font-weight:900}
.btn.ghost{background:rgba(255,255,255,.06);color:var(--tx)}
.ta{width:100%;margin-top:10px;padding:12px;border-radius:16px;border:1px solid var(--bd);background:rgba(255,255,255,.04);color:var(--tx);resize:vertical}
.hint{margin-top:8px;color:var(--mut);font-size:12px;line-height:1.35}
.colors{display:grid;grid-template-columns:repeat(3,1fr);gap:10px;margin-top:10px}
.cbtn{padding:12px;border-radius:14px;border:1px solid var(--bd);font-weight:900;color:#fff}
.log{margin-top:10px;max-height:260px;overflow:auto}
.item{display:flex;align-items:center;justify-content:space-between;padding:10px 0;border-bottom:1px solid var(--bd);gap:12px}
.uid{font-weight:800;font-size:13px}
.ts{color:var(--mut);font-size:12px}
.dot{width:12px;height:12px;border-radius:50%}
.dot.ok{background:var(--ok)} .dot.bad{background:var(--bad)}
nav{position:fixed;left:0;right:0;bottom:0;padding:10px 12px;display:flex;gap:10px;
  background:linear-gradient(180deg,rgba(11,12,16,.25),rgba(11,12,16,.95));backdrop-filter:blur(14px)}
nav button{flex:1;padding:12px;border-radius:16px;border:1px solid var(--bd);background:rgba(255,255,255,.04);color:var(--mut);font-weight:900}
nav button.active{background:rgba(77,163,255,.18);border-color:rgba(77,163,255,.35);color:var(--acc)}
</style>
</head>
<body>
<header>
  <h1>ESP32 Smart Home</h1>
  <div class="sub">Connesso a ESP32-CASA</div>
</header>

<main>
<section class="tab active" id="dash">
  <div class="grid">
    <div class="card">
      <div class="row"><div class="k">Temperatura</div><div class="v" id="t">--</div></div>
      <canvas id="ct" width="360" height="120"></canvas>
    </div>
    <div class="card">
      <div class="row"><div class="k">Umidità</div><div class="v" id="h">--</div></div>
      <canvas id="ch" width="360" height="120"></canvas>
    </div>

    <div class="card">
      <div class="row"><div class="k">Gas</div><div class="v" id="gas">--</div></div>
      <div class="hint" id="gasHint">—</div>
    </div>
    <div class="card">
      <div class="row"><div class="k">Pioggia</div><div class="v" id="rain">--</div></div>
      <canvas id="cr" width="360" height="120"></canvas>
      <div class="hint" id="rainHint">—</div>
    </div>

    <div class="card">
      <div class="row"><div class="k">Porta</div><div class="v" id="door">--</div></div>
      <div class="hint" id="doorHint">Puoi aprire la porta anche nella sezione "Dashboard"</div>
    </div>
    <div class="card">
      <div class="row"><div class="k">Finestra</div><div class="v" id="win">--</div></div>
      <div class="hint" id="winHint">Auto chiusura con la pioggia</div>
    </div>

    <div class="card">
      <div class="row"><div class="k">Ventola</div><div class="v" id="fan">--</div></div>
      <div class="hint">Puoi controllarla sia dal pulsante 2 che dalla sezione "Dashboard"</div>
    </div>
    <div class="card">
      <div class="row"><div class="k">LED</div><div class="v" id="led">--</div></div>
      <div class="hint">Puoi controllare il LED sia dal pulsante 1 che dalla sezione "Dashboard"</div>
    </div>
  </div>
</section>

<section class="tab" id="ctrl">
  <div class="card">
    <div class="row"><div class="k">Door</div><div class="v" id="door2">--</div></div>
    <div class="seg">
      <button onclick="door(1)">APRIRE</button>
      <button onclick="door(0)">CHIUDERE</button>
    </div>
    <div class="seg">
      <button onclick="doorTimed(3000)">APRIRE PER 3s</button>
      <button onclick="doorTimed(6000)">APRIRE PER 6s</button>
    </div>
    <div class="hint">I comandi chiudono la porta automaticamente.</div>
  </div>

  <div class="card">
  <div class="row">
    <div class="k">Window</div>
    <div class="v" id="win2">--</div>
  </div>

  <div class="seg">
    <button onclick="win(1)">OPEN</button>
    <button onclick="win(0)">CLOSE</button>
  </div>

  <div class="seg">
    <button id="winAutoBtn" class="ghost" onclick="windowAuto()">
      AUTO (Rain)
    </button>
  </div>

  <div class="hint" id="winModeHint">Mode: —</div>
</div>


  <div class="card">
    <div class="row"><div class="k">Fan</div><div class="v" id="fan2">--</div></div>
    <div class="seg" id="fanSeg"></div>
  </div>

  <div class="card">
    <div class="row"><div class="k">Colore LED</div><div class="v" id="led2">--</div></div>
    <div class="colors" id="colors"></div>
  </div>

  <div class="card">
    <div class="row"><div class="k">Tentativi di apertura</div><div class="v"></div></div>
    <div class="log" id="log"></div>
    <div class="hint">Verde = accettato | Rosso = rifiutato</div>
  </div>
</section>

<section class="tab" id="lcd">
  <div class="card">
    <div class="row"><div class="k">LCD</div><div class="v">16x2</div></div>
    <textarea id="txt" class="ta" rows="3" placeholder="Opzionale: manda un messaggio personalizzato al display..."></textarea>
    <button class="btn" onclick="sendLCD()">Inviare</button>
    <button class="btn ghost" onclick="clearLCD()">Torna alla impostazione automatica</button>
  </div>
</section>
</main>

<nav>
  <button class="active" data-tab="dash">Dashboard</button>
  <button data-tab="ctrl">Controls</button>
  <button data-tab="lcd">LCD</button>
</nav>

<script>
const $=s=>document.querySelector(s);

const COLORS=[
  {name:'Spenta',css:'#000000'},
  {name:'Rosso',css:'#ff453a'},
  {name:'Viola',css:'#bf5af2'},
  {name:'Blu',css:'#4da3ff'},
  {name:'Verde',css:'#32d74b'},
  {name:'Giallo',css:'#ffd60a'},
  {name:'Bianco',css:'#f2f2f7'}
];

const fanLabels=['SPENTA','ALTA','MEDIA','BASSA'];

document.querySelectorAll('nav button').forEach(b=>{
  b.onclick=()=>{
    document.querySelectorAll('nav button').forEach(x=>x.classList.remove('active'));
    b.classList.add('active');
    document.querySelectorAll('.tab').forEach(t=>t.classList.remove('active'));
    $('#'+b.dataset.tab).classList.add('active');
  };
});

function drawLine(canvas, arr, minV, maxV){
  const ctx=canvas.getContext('2d'), w=canvas.width, h=canvas.height;
  ctx.clearRect(0,0,w,h);
  ctx.fillStyle='rgba(255,255,255,.04)'; ctx.fillRect(0,0,w,h);
  ctx.strokeStyle='rgba(255,255,255,.10)'; ctx.lineWidth=1;
  ctx.beginPath(); ctx.moveTo(0,h-1); ctx.lineTo(w,h-1); ctx.stroke();
  ctx.strokeStyle='rgba(77,163,255,.9)'; ctx.lineWidth=2;
  ctx.beginPath();
  for(let i=0;i<arr.length;i++){
    const x=i*(w/(arr.length-1));
    let v=arr[i];
    let y=h-10-((v-minV)/(maxV-minV))*(h-20);
    y=Math.max(6,Math.min(h-6,y));
    if(i===0) ctx.moveTo(x,y); else ctx.lineTo(x,y);
  }
  ctx.stroke();
}

async function api(path, body){
  const opt = body ? {method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body} : {};
  const r = await fetch(path,opt);
  return r.text();
}

function buildColors(){
  const el=$('#colors'); el.innerHTML='';
  COLORS.forEach((c,i)=>{
    const b=document.createElement('button');
    b.className='cbtn';
    b.style.background=c.css;
    b.textContent=c.name;
    b.onclick=()=>api('/api/lights','v='+i);
    el.appendChild(b);
  });
}

function buildFan(){
  const el=$('#fanSeg'); el.innerHTML='';
  fanLabels.forEach((lab,i)=>{
    const b=document.createElement('button');
    b.textContent=lab;
    b.onclick=()=>api('/api/fan','v='+i);
    el.appendChild(b);
  });
}

function renderLog(list){
  const el=$('#log'); el.innerHTML='';
  if(!list || !list.length){
    el.innerHTML='<div class="hint">Nessun evento</div>';
    return;
  }
  list.forEach(e=>{
    const row=document.createElement('div');
    row.className='item';
    row.innerHTML=
      `<div>
         <div class="uid">${e.uid}</div>
         <div class="ts">${e.ts}</div>
       </div>
       <div class="dot ${e.ok? 'ok':'bad'}"></div>`;
    el.appendChild(row);
  });
}

function setSegActive(containerId, idx){
  const btns=document.querySelectorAll('#'+containerId+' button');
  btns.forEach((b,i)=>b.classList.toggle('active', i===idx));
}

window.door=(v)=>api('/api/door','v='+v);
window.doorTimed=(ms)=>api('/api/door','v=1&ms='+ms);
window.win=(v)=>api('/api/window','v='+v);
window.sendLCD=()=>api('/api/lcd','text='+encodeURIComponent($('#txt').value)).then(()=>$('#lcdHint').textContent='Inviato! Per tornare alla impostazione automatica premi il pulsante sotto.');
window.clearLCD=()=>api('/api/lcd/clear','x=1').then(()=>$('#lcdHint').textContent='Messaggi impostati!');
window.windowAuto = () =>api('/api/window/auto','x=1');


async function tick(){
  const d = await fetch('/api/state',{cache:'no-store'}).then(r=>r.json());

  $('#t').textContent = d.t+'°C';
  $('#h').textContent = d.h+'%';

  $('#gas').textContent = d.gas? 'ALARME':'OK';
  $('#gas').className = 'v '+(d.gas?'bad':'ok');
  $('#gasHint').textContent = d.gas ? ('Buzzer: '+(d.buzz?'ATTIVATO':'DISATTIVATO')) : '—';

  $('#rain').textContent = d.rain? 'BAGNATO':'ASCIUTO';
  $('#rain').className = 'v '+(d.rain?'rain':'ok');
  $('#rainHint').textContent = 'Valore: '+d.rainRaw;

  $('#door').textContent = d.door? 'APERTA':'CHIUSA';
  $('#door2').textContent = $('#door').textContent;

  $('#win').textContent = d.win? 'APERTA':'CHIUSA';
  $('#win2').textContent = $('#win').textContent;

  const autoBtn = $('#winAutoBtn');
  const modeHint = $('#winModeHint');

  if(d.window_auto){
    autoBtn.classList.add('active');
    modeHint.textContent = 'Modo: AUTO (Controllato dalla pioggia)';
  } else {
    autoBtn.classList.remove('active');
    modeHint.textContent = 'Modo: MANUALE';
  }


  $('#fan').textContent = fanLabels[d.fan] ?? d.fan;
  $('#fan2').textContent = $('#fan').textContent;

  $('#led').textContent = COLORS[d.light]?.name ?? d.light;
  $('#led2').textContent = $('#led').textContent;

  setSegActive('fanSeg', d.fan);

  renderLog(d.rfid);

  drawLine($('#ct'), d.histT||[], -10, 50);
  drawLine($('#ch'), d.histH||[], 0, 100);
  drawLine($('#cr'), d.histR||[], 0, 4095);
}

buildColors(); buildFan();
setInterval(tick, 1000); tick();
</script>
</body>
</html>
)rawliteral";
