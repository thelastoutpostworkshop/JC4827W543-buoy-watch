#pragma once
namespace companion {
constexpr char dashboardHtml[]=R"BUOY(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>BuoyWatch · Ocean observations</title>
<style>
*{box-sizing:border-box}body{margin:0;color:#ebf7fe;background:#061623;font:15px/1.45 system-ui,sans-serif;--line:#1e3a4d;--sea:#67eada;--dim:#aac4d3}
main{max-width:1140px;margin:auto;padding:0 4% 48px}header,section>div:first-child,.row,.bar{display:flex;align-items:center;justify-content:space-between;gap:12px;flex-wrap:wrap}
header{padding:22px 0}h1,h2,h3,p{margin:0}h1{font-size:22px;letter-spacing:-.7px;display:flex;align-items:center;gap:11px}
h2{font-size:22px;letter-spacing:-.55px}p,small,footer{color:var(--dim)}small{font-size:13px}
button,input,select{font:inherit;color:inherit;background:#102c3d;border:1px solid var(--line);border-radius:10px;padding:11px 15px}
button,select{cursor:pointer}button:hover,button:focus-visible,input:focus,select:focus{border-color:var(--sea);outline:none}
#status{font-size:13px;color:var(--sea)}#status.warn{color:#ffce83}
#hero{background:linear-gradient(110deg,#103d54,#195275);position:relative;overflow:hidden;padding:30px 32px 42px;border-radius:18px;isolation:isolate}
#hero svg{position:absolute;inset:0;width:100%;height:100%;z-index:-1}
#kicker{font-size:12px;letter-spacing:2px;font-weight:700;color:#9af4e6}
#value{font-size:clamp(42px,7vw,78px);line-height:1.25;font-weight:650;letter-spacing:-2px;font-variant-numeric:tabular-nums}
#station{max-width:64%;font-weight:550;font-size:18px}#when{margin-top:7px;color:#cae1f1}
#metrics,#daily{display:grid;grid-template-columns:repeat(5,1fr);gap:10px;margin-top:14px}
#metrics{grid-template-columns:repeat(6,minmax(0,1fr))}
#metrics button{text-align:left;padding:14px 11px;line-height:1.75}#metrics button[aria-pressed=true]{background:#11444c;border-color:var(--sea)}
#metrics strong{display:block;font-size:19px;white-space:nowrap}#metrics small{display:block}
section{margin-top:34px}#daily{background:#0e2536;border-radius:14px;gap:0;padding:19px 4px}
#daily div{padding:0 16px;border-left:1px solid var(--line)}#daily div:first-child{border:none}
#daily strong{font-size:20px;color:#ffd592;display:block;margin:5px 0}#daily small{display:block}
#directory{margin-top:15px}details{border-top:1px solid var(--line);padding:0 4px}
summary{cursor:pointer;list-style:none;display:grid;grid-template-columns:72px minmax(0,1fr) 18% 126px 16px;align-items:center;gap:14px;padding:15px 0}
summary::-webkit-details-marker{display:none}summary:hover,.id{color:var(--sea)}summary:after{content:'+';color:var(--sea);font-size:20px}details[open] summary:after{content:'−'}
summary strong{text-align:right;font-variant-numeric:tabular-nums}.track{height:6px;background:#19384d;border-radius:6px}.track b{display:block;height:100%;background:var(--sea);border-radius:6px}
.more{display:grid;grid-template-columns:repeat(auto-fit,minmax(122px,1fr));gap:13px;background:#102737;padding:18px;border-radius:10px;margin:0 0 16px}
.more small{display:block;margin-bottom:4px}.more p{grid-column:1/-1;font-size:13px}
.filters{display:flex;gap:8px}#pages{margin-top:16px}footer{padding-top:36px;font-size:13px}input{min-width:0;width:215px}
@media(max-width:960px){#metrics{grid-template-columns:repeat(3,minmax(0,1fr))}}
@media(max-width:750px){main{padding:0 16px 30px}#hero{padding:21px 16px 56px}#hero svg{top:auto;height:min(34vw,176px)}
#hero:after{content:'';position:absolute;inset:0;background:linear-gradient(90deg,#103d54b3 0%,#103d54b3 42%,transparent 72%);z-index:-1}
#kicker{font-size:11px;letter-spacing:1.4px}
#station{font-size:15px;max-width:59%;min-height:44px;overflow-wrap:anywhere}#when{font-size:12px}#metrics{display:flex;overflow:auto;padding-bottom:5px}
#metrics button{padding:9px 13px;flex:1 0 124px}#metrics strong{font-size:17px}
#daily{grid-template-columns:1fr 1fr;row-gap:19px}#daily div:nth-child(odd){border:none}
summary{grid-template-columns:52px minmax(0,1fr) 81px 12px;gap:7px;font-size:14px;overflow-wrap:anywhere}summary strong{font-size:13px}.track{display:none}
input{width:100%}.filters{width:100%}#status{font-size:12px}header{padding:16px 0}}
</style></head>
<body><main>
<header><h1><svg width="34" height="26" viewBox="0 0 34 26" fill="none" stroke="#67eada" stroke-width="3" stroke-linecap="round"><path d="M2 7q7-7 15 0t15 0M2 18q7-7 15 0t15 0"/></svg>BuoyWatch</h1>
<div id="status" role="status">Connecting to the display…</div></header>
<div id="hero">
<svg viewBox="0 0 1000 270" preserveAspectRatio="xMaxYMid slice" aria-hidden="true">
<defs><linearGradient id="a" x2="0" y2="1"><stop stop-color="#ffdea0"/><stop offset="1" stop-color="#ee9961"/></linearGradient></defs>
<circle cx="783" cy="177" r="97" fill="url(#a)"/>
<g stroke="#114361" fill="none" stroke-width="3"><path d="M639 151h175m32 9h67m-205 9h201m-265 13h325"/></g>
<path fill="#20728a" d="M0 265Q213 220 387 221T633 193T880 176T1050 163V300H0"/>
<path fill="#11506b" d="M0 273Q165 253 368 229T645 219T888 200T1050 186V300H0"/>
<g transform="translate(752 98) rotate(6 50 75)" stroke="#102c42" stroke-width="5" stroke-linejoin="round">
<path fill="none" d="M25 113L41 22H55L72 113M33 69L58 50L41 34M30 78L69 101M65 75L30 106"/>
<path fill="#ffb448" d="M0 107H96L84 133H15Z"/><path stroke="#fff4ce" d="M8 118H89"/>
<path fill="#ffae5d" d="M34 27H62V17H34Z"/><path d="M48 19V7"/><circle cx="48" cy="3" r="6" fill="#fff7bb" stroke="#ffae5d"/></g>
<path fill="#09314b" stroke="#51b9be" stroke-width="3" d="M-10 273Q116 241 304 260T560 241T784 230T1010 210V300H-10Z"/>
<path fill="#09253c" d="M0 280Q254 278 466 265T752 259T1020 243V295H0"/>
</svg>
<div id="kicker">OCEAN OBSERVATIONS</div><div id="value">—</div><div id="station">Waiting for reports</div><p id="when"></p>
</div>
<div id="metrics" aria-label="Choose a ranking"></div>
<section><div><h2>Daily ocean report</h2><small id="coverage"></small></div><div id="daily"></div></section>
<section><div><h2 id="scope">Reporting buoys</h2><div class="filters"><input type="search" id="search" aria-label="Search by station" placeholder="Station ID or name"><select id="units" aria-label="Measurement units"><option value="auto">Display units</option><option value="si">Metric</option><option value="us">Imperial</option></select></div></div>
<div id="directory"></div><div class="bar" id="pages"><button id="prev">Previous</button><small id="page"></small><button id="next">Next</button></div></section>
<footer>NOAA National Data Buoy Center · Times follow this browser. For observation only. Check official forecasts before heading out.</footer>
</main>
<script>
'use strict';
const $=id=>document.getElementById(id),labels=['Waves','Wind','Pressure','Warmest','Coldest','Wave rise'],keys=[4,5,6,7,7,8],names=['Highest waves','Strongest wind','Lowest pressure','Warmest water','Coldest water','Fastest wave rise'];
const el=(tag,s,cls)=>{const n=document.createElement(tag);if(s!==undefined)n.textContent=s;if(cls)n.className=cls;return n};
let data,metric=0,page=0,us=false,wind=0,selected='',lost=false;
function coordinates(r){return r[12]==null||r[13]==null?'—':r[12].toFixed(2)+', '+r[13].toFixed(2)}
function time(t){return t?new Date(t*1000).toLocaleString(undefined,{month:'short',day:'numeric',hour:'numeric',minute:'2-digit'}):'—'}
function value(v,k){
 if(!Number.isFinite(v))return '—';
 let u=us?['ft','mph','inHg','°F','ft/h','s','mph','°','inHg/h']:['m','m/s','hPa','°C','m/h','s','m/s','°','hPa/h'];
 if(k===0||k===4)v*=us?3.28084:1;
 if(k===1||k===6){v*=wind===1?3.6:wind===2?3600/1852:us?2.236936:1;if(wind)u[k]=wind===1?'km/h':'kn'}
 if(k===2||k===8)v*=us ? .029529983 : 1;
 if(k===3&&us)v=v*1.8+32;
 return v.toFixed(k===7?0:us&&(k===2||k===8)?2:1)+' '+u[k];
}
function measured(r,i){return r&&r[keys[i]]!=null&&(i!==5||r[8]>0)}
function stamp(i){return i===0||i===5?3:2}
function sort(rows,i){
 const k=keys[i],d=i===2||i===4?1:-1;
 return rows.slice().sort((a,b)=>Number(a[k]===null)-Number(b[k]===null)||d*(a[k]-b[k])||b[stamp(i)]-a[stamp(i)]||a[0].localeCompare(b[0]));
}
function render(){
 if(!data)return;
 us=$('units').value==='auto'?data.units===1:$('units').value==='us';wind=$('units').value==='auto'?data.wind:0;
 const rows=data.stations,k=keys[metric],ranked=sort(rows,metric);
 const state=lost?'Disconnected':data.cached?'Saved snapshot':data.fault?'Retrying':data.fetched?'Updated':'Waiting for NOAA';
 $('status').textContent=state+(data.fetched?' · '+time(data.fetched):'');$('status').className=lost||data.cached||data.fault?'warn':'';
 $('scope').textContent=data.region+' · '+rows.length+' buoys';
 $('metrics').replaceChildren();
 labels.forEach((label,i)=>{
  const winner=sort(rows,i)[0],btn=el('button');
  btn.append(el('small',label),el('strong',measured(winner,i)?value(winner[keys[i]],keys[i]-4):'—'),el('small',measured(winner,i)?winner[0]:'No reading'));
  btn.setAttribute('aria-pressed',i===metric);btn.onclick=()=>{metric=i;page=0;selected='';render();$('metrics').children[i].focus({preventScroll:true})};
  $('metrics').append(btn);
 });
 const best=ranked[0],ok=measured(best,metric);
 $('kicker').textContent=(data.region+'  /  '+names[metric]).toUpperCase();
 $('value').textContent=ok?value(best[k],k-4):'—';
 $('station').textContent=ok?best[0]+(best[1]!==best[0]?'  ·  '+best[1]:''):'No reading available';
 $('when').textContent=ok?'Observed '+time(best[stamp(metric)]):'';
 $('coverage').textContent='Worldwide · '+(data.since?'Last 24 h, collecting since '+time(data.since):'Collecting observations');
 $('daily').replaceChildren();
 data.daily.forEach((r,i)=>{
  const box=el('div');box.append(el('small',['Peak waves','Peak wind','Low pressure','Wave rise','Pressure fall'][i]),el('strong',r?value(r[1],[0,1,2,4,8][i]):'—'),el('small',r?r[0]+(data.records&(1<<i)?' · Record':''):'Waiting'),el('small',r?time(r[2]):''));
  $('daily').append(box);
 });
 const q=$('search').value.toLowerCase().trim(),list=ranked.filter(r=>(r[0]+' '+r[1]).toLowerCase().includes(q));
 const pages=Math.ceil(list.length/10);page=Math.max(0,Math.min(page,pages-1));
 const vals=rows.filter(r=>r[k]!=null).map(r=>r[k]),high=Math.max(...vals),low=Math.min(...vals);
 $('directory').replaceChildren();
 if(!list.length)$('directory').append(el('p','No matching reports.'));
 list.slice(page*10,page*10+10).forEach(r=>{
  const box=el('details'),s=el('summary'),track=el('div',undefined,'track'),b=el('b');
  b.style.width=(r[k]==null?0:high===low?100:8+92*(r[k]-low)/(high-low))+'%';track.append(b);
  s.append(el('span',r[0],'id'),el('span',r[0]!==r[1]?r[1]:coordinates(r)),track,el('strong',value(r[k],k-4)));
  const more=el('div',undefined,'more');
  ['Waves','Wind','Pressure','Water','Wave change','Peak period','Gust','Wind from'].forEach((key,j)=>{const n=el('div');n.append(el('small',key),el('strong',value(r[j+4],j)));more.append(n)});
  more.append(el('p','Report '+time(r[2])+' · Waves '+time(r[3])+' · '+coordinates(r)));
  box.append(s,more);box.open=selected===r[0];
  box.ontoggle=()=>{if(box.open){selected=r[0];for(const other of $('directory').children)if(other!==box)other.open=false}else if(selected===r[0])selected=''};
  $('directory').append(box);
 });
 $('page').textContent=pages?(page+1)+' / '+pages+' · '+list.length+' stations':'';
 $('prev').disabled=!page;$('next').disabled=page+1>=pages;
}
$('search').oninput=()=>{page=0;render()};$('units').onchange=render;
$('prev').onclick=()=>{page--;render()};$('next').onclick=()=>{page++;render()};
async function refresh(){
 try{const r=await fetch('/data',{cache:'no-store',signal:AbortSignal.timeout?.(12000)});if(!r.ok)throw Error();data=await r.json();lost=false;render()}
 catch(e){lost=true;$('status').textContent='Disconnected · Retrying';$('status').className='warn';if(data)render()}
 finally{setTimeout(refresh,lost?10000:30000)}
}
refresh();
</script></body></html>)BUOY";
} // namespace companion
