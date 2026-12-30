// gt5_dashboard_page.h - the phone dashboard's page (gt5_dashboard.cpp sends it as it is). One file with everything in it: it loads nothing.
// %VIDEO% is where gt5_black_video.h's goes: a phone keeps its screen on while one plays.
#pragma once

static const char kDashboardPage[] =
R"PAGE(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="mobile-web-app-capable" content="yes"><meta name="apple-mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-status-bar-style" content="black-translucent"><meta name="theme-color" content="#0f1013">
<title>GT5</title><link rel="icon" href="data:,">
<style>
:root{--u:min(1vh,.5vw)}
@supports (height:1dvh){:root{--u:min(1dvh,.5dvw)}}
*{box-sizing:border-box;margin:0;-webkit-tap-highlight-color:transparent}
html,body{height:100%;background:#0f1013;color:#f3f4f6;overflow:hidden;user-select:none;-webkit-user-select:none;touch-action:manipulation}
body{font:600 calc(5*var(--u))/1 "DIN Alternate","Bahnschrift","Roboto Condensed",system-ui,"Segoe UI",Roboto,sans-serif;font-variant-numeric:tabular-nums;
 padding:env(safe-area-inset-top) env(safe-area-inset-right) env(safe-area-inset-bottom) env(safe-area-inset-left)}
#d{display:grid;height:100%;padding:calc(4*var(--u)) calc(5*var(--u));gap:calc(4*var(--u)) calc(5*var(--u));
 grid-template:"r r r" calc(13*var(--u)) "a g b" 1fr / 1fr auto 1fr}
small{display:block;font-size:calc(4.6*var(--u));font-weight:500;color:#9197a3;letter-spacing:.02em}
small+*{margin-top:calc(1.4*var(--u))}
#r{grid-area:r;display:flex;gap:calc(.8*var(--u))}
#r i{flex:1;background:#1f222a;border-radius:calc(1*var(--u))}
#r i.x{background:#f3f4f6}#r i.y{background:#f2a72e}#r i.z{background:#e1222b}
#r.s i{background:#e1222b;animation:f .12s steps(2,jump-none) infinite alternate}
@keyframes f{to{background:#5a1216}}
#g{grid-area:g;display:grid;grid-template:1fr auto / calc(3*var(--u)) calc(44*var(--u)) calc(3*var(--u));gap:calc(2*var(--u));justify-items:center}
#gear{font-size:calc(52*var(--u));line-height:.86;align-self:center;font-weight:700}
.p{align-self:stretch;width:100%;background:#1f222a;border-radius:calc(1*var(--u));display:flex;align-items:flex-end;overflow:hidden}
.p b{width:100%;height:0;background:#e1222b}#thr b{background:#3fb56b}
#sp{grid-column:1/-1;display:flex;align-items:baseline;gap:calc(2*var(--u));font-size:calc(21*var(--u));font-weight:700}
#sp small{font-size:calc(6*var(--u));min-width:calc(14*var(--u));margin:0}
#spd{min-width:1.68em;text-align:right}
.c{display:flex;flex-direction:column;justify-content:space-between;min-width:0;white-space:nowrap}
#a{grid-area:a}#b{grid-area:b;align-items:flex-end;text-align:right}
.big{font-size:calc(13*var(--u))}.big em{font-style:normal;color:#9197a3;font-size:.6em}
#cur{font-size:calc(17*var(--u));font-weight:700}
#del{font-size:calc(9*var(--u));height:1em;margin-top:calc(1*var(--u))}
.two{display:flex;gap:calc(7*var(--u))}.mid{font-size:calc(8.4*var(--u))}
#ty{display:grid;grid-template-columns:auto auto auto auto;gap:calc(2*var(--u)) calc(2*var(--u));align-items:center;font-size:calc(6*var(--u))}
#ty u{display:flex;align-items:flex-end;width:calc(7*var(--u));height:calc(13*var(--u));background:#1f222a;border-radius:calc(1.8*var(--u));overflow:hidden}
#ty b{width:100%}#ty span{min-width:1.7em}#ty span:nth-of-type(odd){text-align:right}#ty span:nth-of-type(even){text-align:left}
#fu{width:calc(48*var(--u))}#fu div{display:flex;justify-content:space-between;align-items:baseline}#fu span{font-size:calc(6*var(--u))}
#fb{height:calc(3.4*var(--u));background:#1f222a;border-radius:calc(1*var(--u));overflow:hidden}#fb b{display:block;height:100%;background:#f3f4f6}
.good{color:#45c878}.bad{color:#ff5a61}
.h{visibility:hidden}
#w{position:fixed;inset:0;display:none;flex-direction:column;gap:calc(4*var(--u));align-items:center;justify-content:center;font-size:calc(8*var(--u));text-align:center;padding:0 8vw}
.i #d{opacity:.3;transition:opacity .4s}.n #d{opacity:0}.n #w{display:flex}
video{position:fixed;left:0;bottom:0;width:1px;height:1px;opacity:.01}
@media (max-aspect-ratio:1/1){:root{--u:min(1vw,.5vh)}
#d{grid-template:"r r" calc(12*var(--u)) "g g" auto "a b" 1fr / 1fr 1fr;gap:calc(7*var(--u)) calc(3*var(--u))}
#g{justify-content:center}#cur{font-size:calc(12*var(--u))}#fu{width:calc(42*var(--u))}.two{flex-direction:column;gap:calc(4*var(--u))}.c{justify-content:flex-start;gap:calc(7*var(--u))}}
</style></head><body class="n">
<div id="d">
<div id="r"></div>
<div class="c" id="a"><div id="lp"><small data-t="0"></small><div class="big" id="lap"></div></div>
<div id="tm"><small data-t="1"></small><div id="cur"></div><div id="del"></div></div>
<div class="two"><div id="la"><small data-t="2"></small><div class="mid" id="last"></div></div><div id="be"><small data-t="3"></small><div class="mid" id="best"></div></div></div></div>
<div id="g"><div class="p" id="brk"><b></b></div><div id="gear"></div><div class="p" id="thr"><b></b></div><div id="sp"><div id="spd"></div><small id="un"></small></div></div>
<div class="c" id="b"><div id="ps"><small data-t="4"></small><div class="big" id="pos"></div></div>
<div id="ty"></div>
<div id="fu"><div><small data-t="5"></small><span id="fl"></span></div><div id="fb"><b></b></div></div></div>
</div>
<div id="w"><div id="wt"></div><small id="wf" data-t="8"></small></div>
<video id="v" muted playsinline preload="auto"></video>
<script>
(function(){
var T={en:["Lap","Time","Last","Best","Position","Fuel","Waiting for a race","No connection to the game","Tap for full screen","laps"],
zh:["圈","时间","上一圈","最快圈","名次","燃油","等待比赛","未连接到游戏","点按进入全屏","圈"],
es:["Vuelta","Tiempo","Última","Mejor","Posición","Combustible","Esperando una carrera","Sin conexión con el juego","Toca para pantalla completa","vueltas"],
pt:["Volta","Tempo","Última","Melhor","Posição","Combustível","Aguardando uma corrida","Sem conexão com o jogo","Toque para tela cheia","voltas"],
fr:["Tour","Temps","Dernier","Meilleur","Position","Carburant","En attente d'une course","Pas de connexion au jeu","Touchez pour le plein écran","tours"],
it:["Giro","Tempo","Ultimo","Migliore","Posizione","Carburante","In attesa di una gara","Nessuna connessione al gioco","Tocca per lo schermo intero","giri"],
de:["Runde","Zeit","Letzte","Beste","Position","Tank","Warten auf ein Rennen","Keine Verbindung zum Spiel","Tippen für Vollbild","Runden"],
ru:["Круг","Время","Последний","Лучший","Позиция","Топливо","Ожидание гонки","Нет связи с игрой","Нажмите для полного экрана","кр."]};
var L=navigator.language||"en",W=T[L.slice(0,2)]||T.en,$=function(i){return document.getElementById(i)},B=document.body;
document.documentElement.lang=T[L.slice(0,2)]?L:"en";
[].forEach.call(document.querySelectorAll("[data-t]"),function(e){e.textContent=W[e.getAttribute("data-t")]});
var N=30,cells=[],i,e;
for(i=0;i<N;i++){e=document.createElement("i");$("r").appendChild(e);cells.push(e)}
var ty=[];
[0,1,2,3].forEach(function(k){var u=document.createElement("u"),b=document.createElement("b"),s=document.createElement("span");
 u.appendChild(b);if(k%2){$("ty").appendChild(u);$("ty").appendChild(s)}else{$("ty").appendChild(s);$("ty").appendChild(u)}ty.push([b,s])});
var unit=null;try{unit=localStorage.unit}catch(x){}
var d=null,seen=0,rev=0,top_=6000,last=0,es=null,drawn={},fuel={lap:-1,at:0,use:[]};
function now(){return Date.now()}
function put(id,t){if(drawn[id]!==t){drawn[id]=t;$(id).textContent=t}}
function show(id,on){if(drawn["."+id]!==on){drawn["."+id]=on;$(id).className=$(id).className.replace(/ ?\bh\b/,"")+(on?"":" h")}}
function time(ms,n){var m=Math.floor(ms/60000),s=(Math.floor(ms/Math.pow(10,3-n))%(60*Math.pow(10,n)))/Math.pow(10,n);return m+":"+(s<10?"0":"")+s.toFixed(n)}
function mix(a,b,k){return"rgb("+a.map(function(v,i){return Math.round(v+(b[i]-v)*k)}).join()+")"}
function heat(t){var c=[47,127,208],o=[232,237,242],h=[225,34,43];return t<120?mix(c,o,Math.max(0,Math.min(1,(t-80)/40))):mix(o,h,Math.min(1,(t-120)/30))}
function of(a,b){var h=$(a[0]),k=a[0];if(drawn[k]!==a[1]+"/"+b){drawn[k]=a[1]+"/"+b;h.textContent=a[1];if(b){var m=document.createElement("em");m.textContent=" / "+b;h.appendChild(m)}}}
function body(c){if(B.className!==c)B.className=c}
function got(m){
 last=now();
 if(!m.on){d=null;body(seen&&last-seen<300000?"i":"n");put("wt",W[6]);$("r").className="";return}
 seen=last;d=m;body("");
 if(!unit)unit=m.u||(/^en-(US|GB)/.test(L)?"mph":"kmh");
 put("gear",""+(m.g||"R"));
 put("spd",""+Math.round(m.v*(unit==="mph"?.621371:1)));put("un",unit==="mph"?"mph":"km/h");
 $("thr").firstChild.style.height=100*m.t+"%";$("brk").firstChild.style.height=100*m.b+"%";
 var lap=m.l!==undefined;
 show("lp",lap&&m.l>0);if(lap&&m.l>0)of(["lap",m.l],m.L);
 show("tm",lap);if(lap)put("cur",time(m.c,1));
 show("la",!!m.a);if(m.a)put("last",time(m.a,3));
 show("be",!!m.e);if(m.e)put("best",time(m.e,3));
 put("del",m.d===undefined?"":(m.d<0?"\u2212":"+")+Math.abs(m.d).toFixed(2));$("del").className=m.d<0?"good":"bad";
 show("ps",!!m.p);if(m.p)of(["pos",m.p],m.n);
 show("ty",!!m.w);
 if(m.w)ty.forEach(function(q,k){q[0].style.height=100*m.w[k]+"%";q[0].style.background=heat(m.h[k]);var s=""+Math.round(100*m.w[k]);if(q[1].textContent!==s)q[1].textContent=s;q[1].className=m.w[k]<.3?"bad":""});
 show("fu",!!m.F);
 if(m.F){
  if(m.l!==fuel.lap){if(m.l===fuel.lap+1&&fuel.at>m.f)fuel.use.push(fuel.at-m.f);else fuel.use=[];if(fuel.use.length>3)fuel.use.shift();fuel.lap=m.l;fuel.at=m.f}
  var n=fuel.use.length,sum=fuel.use.reduce(function(x,y){return x+y},0);
  put("fl",n&&sum>0?(m.f/(sum/n)).toFixed(1)+" "+W[9]:Math.round(100*m.f/m.F)+" %");
  $("fb").firstChild.style.width=100*Math.min(1,m.f/m.F)+"%"}
}
function frame(){
 requestAnimationFrame(frame);
 var to=d?d.r:0;if(d&&!d.R&&to>top_)top_=to;
 rev+=(to-rev)*.45;
 var k=d?Math.min(N,Math.round(N*rev/(d.R||top_))):0,c=d&&d.s?"s":"";
 if($("r").className!==c)$("r").className=c;
 for(var i=0;i<N;i++){var q=i<k?(i<19?"x":i<26?"y":"z"):"";if(cells[i].className!==q)cells[i].className=q}
}
function open_(){if(es)es.close();last=now();es=new EventSource("s");es.onmessage=function(e){got(JSON.parse(e.data))}}
setInterval(function(){if(!document.hidden&&now()-last>4000){d=null;put("wt",W[7]);body("n");open_()}},1000);
document.addEventListener("visibilitychange",function(){if(document.hidden){if(es)es.close()}else open_()});
$("sp").addEventListener("click",function(){unit=unit==="mph"?"kmh":"mph";try{localStorage.unit=unit}catch(x){}});
)PAGE"
R"PAGE(var v=$("v");v.src="data:video/mp4;base64,%VIDEO%";
v.addEventListener("timeupdate",function(){if(v.currentTime>3)v.currentTime=0});
document.addEventListener("click",function(){
 v.play().catch(function(){});
 var h=document.documentElement,f=h.requestFullscreen||h.webkitRequestFullscreen;
 if(f&&!document.fullscreenElement&&!document.webkitFullscreenElement){var p=f.call(h);if(p&&p.then)p.then(function(){if(screen.orientation&&screen.orientation.lock)screen.orientation.lock("landscape").catch(function(){})},function(){})}
});
if(!(document.documentElement.requestFullscreen||document.documentElement.webkitRequestFullscreen))$("wf").textContent="";
put("wt",W[6]);open_();frame();
})();
</script></body></html>
)PAGE";
