// 内嵌网页（放在 PROGMEM 里，经 / 返回）。
// 页面不依赖任何外网资源，纯 AP 热点模式下也能完整打开。
#pragma once
#include <Arduino.h>

static const char PAGE_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="theme-color" content="#0f1420">
<title>ESP8266 温湿度监测</title>
<style>
:root{--bg:#0f1420;--card:#1a2233;--line:#2a3550;--txt:#e8eefc;--sub:#8fa0bf;--hot:#ff5a5a;--blue:#4da3ff}
*{box-sizing:border-box}
body{margin:0;background:radial-gradient(1200px 600px at 10% -10%,#1b2846 0,var(--bg) 55%);color:var(--txt);font-family:-apple-system,BlinkMacSystemFont,"Segoe UI","PingFang SC","Microsoft YaHei",sans-serif;min-height:100vh}
.wrap{max-width:1080px;margin:0 auto;padding:22px 16px 40px}
header{display:flex;justify-content:space-between;align-items:center;gap:12px;margin-bottom:16px;flex-wrap:wrap}
h1{font-size:20px;margin:0;font-weight:600;letter-spacing:.3px}
.badge{font-size:12px;padding:4px 10px;border-radius:999px;background:#1f2c47;color:#b9c8e6;border:1px solid var(--line);word-break:break-all}
.grid{display:grid;grid-template-columns:290px 1fr;gap:16px;align-items:stretch}
@media(max-width:820px){.grid{grid-template-columns:1fr}}
.card{background:linear-gradient(180deg,#1b2438,#151c2c);border:1px solid var(--line);border-radius:16px;padding:18px;box-shadow:0 8px 24px rgba(0,0,0,.25)}
.now{display:flex;flex-direction:column;gap:14px}
.lbl{font-size:12px;color:var(--sub);letter-spacing:1px;margin-bottom:4px}
.metric{display:flex;align-items:baseline;gap:8px}
.metric .v{font-size:46px;font-weight:700;line-height:1}
.metric .u{font-size:16px;color:var(--sub)}
.temp .v{color:var(--hot)} .hum .v{color:var(--blue)}
.meta{display:grid;grid-template-columns:1fr 1fr;gap:10px;margin-top:2px}
.meta div{background:#111827;border:1px solid var(--line);border-radius:10px;padding:8px 10px}
.meta span{display:block;font-size:11px;color:var(--sub)}
.meta b{font-size:14px;font-weight:600}
.chartbox{display:flex;flex-direction:column;min-height:330px}
.charthead{display:flex;justify-content:space-between;align-items:center;margin-bottom:8px;gap:8px;flex-wrap:wrap}
.charthead h2{font-size:14px;margin:0;font-weight:600;color:#cfdaf2}
.legend{display:flex;gap:14px;font-size:12px;color:var(--sub)}
.dot{display:inline-block;width:8px;height:8px;border-radius:50%;margin-right:5px;vertical-align:middle}
.upd{font-size:11px;color:var(--sub);display:inline-flex;align-items:center;gap:6px;white-space:nowrap}
.upd i{width:7px;height:7px;border-radius:50%;background:#39d98a;display:inline-block;animation:pulse 2s infinite}
.upd.err i{background:#ff5a5a}
@keyframes pulse{0%{opacity:1}50%{opacity:.2}100%{opacity:1}}
canvas{width:100%;flex:1;min-height:270px;display:block}
details{margin-top:16px}
summary{cursor:pointer;color:#cfdaf2;font-size:13px;user-select:none}
form{display:flex;gap:8px;flex-wrap:wrap;margin-top:10px}
input{background:#0f1626;border:1px solid var(--line);color:var(--txt);padding:9px 12px;border-radius:9px;font-size:14px;outline:none;flex:1 1 140px}
input:focus{border-color:var(--blue)}
button{background:var(--blue);color:#06101f;border:0;border-radius:9px;padding:9px 16px;font-size:14px;font-weight:700;cursor:pointer}
button:active{transform:translateY(1px)}
.hint{font-size:12px;color:var(--sub);line-height:1.8;margin-top:8px}
</style>
</head>
<body>
<div class="wrap">
  <header>
    <h1>ESP8266 温湿度监测</h1>
    <div class="badge" id="netinfo">连接中…</div>
  </header>
  <div class="grid">
    <div class="card now">
      <div>
        <div class="lbl">当前温度</div>
        <div class="metric temp"><div class="v" id="temp">--</div><div class="u">°C</div></div>
      </div>
      <div>
        <div class="lbl">当前湿度</div>
        <div class="metric hum"><div class="v" id="hum">--</div><div class="u">%RH</div></div>
      </div>
      <div class="meta">
        <div><span>超声波距离</span><b id="dist">--</b></div>
        <div><span>灯效状态</span><b id="mode">--</b></div>
        <div><span>已运行</span><b id="uptime">--</b></div>
        <div><span>数据更新</span><b id="status">--</b></div>
      </div>
    </div>
    <div class="card chartbox">
      <div class="charthead">
        <h2>最近 5 分钟温湿度变化</h2>
        <div style="display:flex;align-items:center;gap:14px;flex-wrap:wrap">
          <div class="legend"><span><i class="dot" style="background:#ff5a5a"></i>温度 °C</span><span><i class="dot" style="background:#4da3ff"></i>湿度 %RH</span></div>
          <span class="upd" id="upd"><i></i>每 2 秒自动更新</span>
        </div>
      </div>
      <canvas id="chart"></canvas>
    </div>
  </div>
  <details>
    <summary>WiFi 设置（连上家里的路由器后，同一局域网内的手机/电脑都能访问本页面）</summary>
    <form id="wifiForm">
      <input id="ssid" placeholder="WiFi 名称（仅支持 2.4G）" maxlength="32" autocomplete="off">
      <input id="pass" placeholder="WiFi 密码" type="password" maxlength="64" autocomplete="off">
      <button type="submit">保存并连接</button>
    </form>
    <div class="hint" id="wifiMsg">
      未联网时：手机/电脑连接热点 <b>ESP8266-Weather</b>（密码 <b>12345678</b>），浏览器打开 <b>http://192.168.4.1</b>。<br>
      联网后：同一 WiFi 下打开设备 IP 或 <b>http://esp8266-weather.local</b>，热点同时保持开启。<br>
      保存后设备会自动重启并连接路由器；若连接失败，热点不受影响，可重新填写。
    </div>
  </details>
</div>
<script>
(function(){
  var $=function(id){return document.getElementById(id)};
  var last=null, failCount=0;
  var cv=$('chart'), ctx=cv.getContext('2d');
  var PAD={l:40,r:44,t:14,b:26};

  function fit(){
    var dpr=window.devicePixelRatio||1;
    var w=cv.clientWidth||600, h=cv.clientHeight||270;
    if(cv.width!==Math.round(w*dpr)||cv.height!==Math.round(h*dpr)){
      cv.width=Math.round(w*dpr); cv.height=Math.round(h*dpr);
    }
    ctx.setTransform(dpr,0,0,dpr,0,0);
    return {w:w,h:h};
  }

  function draw(){
    if(!last) return;
    var sz=fit(), w=sz.w, h=sz.h;
    ctx.clearRect(0,0,w,h);
    var W=300, now=last.uptime||0;
    var pts=(last.hist||[]).filter(function(p){return now-p[0]<=W;});
    var tmin=Infinity,tmax=-Infinity;
    pts.forEach(function(p){ if(p[1]<tmin)tmin=p[1]; if(p[1]>tmax)tmax=p[1]; });
    if(!pts.length){ tmin=10; tmax=35; }
    tmin=Math.floor(tmin)-1; tmax=Math.ceil(tmax)+1;
    if(tmax-tmin<4){ var mid=(tmax+tmin)/2; tmin=Math.floor(mid-2); tmax=tmin+4; }
    var Hmin=0,Hmax=100;
    var x0=PAD.l, x1=w-PAD.r, y0=PAD.t, y1=h-PAD.b;
    var X=function(t){ return x0 + (x1-x0)*(1-Math.max(0,Math.min(W,now-t))/W); };
    var Yt=function(v){ return y1 - (y1-y0)*(v-tmin)/(tmax-tmin); };
    var Yh=function(v){ return y1 - (y1-y0)*(v-Hmin)/(Hmax-Hmin); };

    ctx.font='11px -apple-system,"Segoe UI","Microsoft YaHei",sans-serif';
    ctx.lineWidth=1;
    for(var i=0;i<=4;i++){
      var y=y0+(y1-y0)*i/4;
      ctx.strokeStyle='rgba(255,255,255,.07)';
      ctx.beginPath();ctx.moveTo(x0,y);ctx.lineTo(x1,y);ctx.stroke();
      ctx.fillStyle='#ff8a8a'; ctx.textAlign='right'; ctx.textBaseline='middle';
      ctx.fillText((tmax-(tmax-tmin)*i/4).toFixed(1), x0-6, y);
      ctx.fillStyle='#6fb7ff'; ctx.textAlign='left';
      ctx.fillText(Math.round(Hmax-(Hmax-Hmin)*i/4), x1+6, y);
    }
    ctx.fillStyle='#7f8ea8'; ctx.textAlign='center'; ctx.textBaseline='top';
    for(var s=5;s>=0;s--){
      var x=x0+(x1-x0)*(1-s/5);
      ctx.strokeStyle='rgba(255,255,255,.05)';
      ctx.beginPath();ctx.moveTo(x,y0);ctx.lineTo(x,y1);ctx.stroke();
      ctx.fillText(s===0?'现在':('-'+s+'分'), x, y1+7);
    }

    function line(yfn, idx, color, fmt, below){
      if(!pts.length) return;
      var out=pts.map(function(p){return [X(p[0]), yfn(p[idx])];});
      ctx.strokeStyle=color; ctx.lineWidth=2; ctx.lineJoin='round'; ctx.lineCap='round';
      ctx.beginPath();
      out.forEach(function(pt,i){ i?ctx.lineTo(pt[0],pt[1]):ctx.moveTo(pt[0],pt[1]); });
      ctx.stroke();
      if(out.length===1){ ctx.fillStyle=color; ctx.beginPath(); ctx.arc(out[0][0],out[0][1],3,0,7); ctx.fill(); }
      var lp=out[out.length-1];
      ctx.fillStyle=color; ctx.beginPath(); ctx.arc(lp[0],lp[1],4,0,7); ctx.fill();
      var txt=fmt(pts[pts.length-1][idx]);
      ctx.font='bold 11px sans-serif'; ctx.textBaseline=below?'top':'bottom';
      var right=lp[0]>x1-52;
      ctx.textAlign=right?'right':'left';
      ctx.fillText(txt, lp[0]+(right?-8:8), lp[1]+(below?7:-7));
    }
    line(Yt,1,'#ff5a5a',function(v){return v.toFixed(1)+'°';},false);
    line(Yh,2,'#4da3ff',function(v){return Math.round(v)+'%';},true);

    if(!pts.length){
      ctx.fillStyle='#7f8ea8'; ctx.font='13px sans-serif'; ctx.textAlign='center'; ctx.textBaseline='middle';
      ctx.fillText('等待温度数据…',(x0+x1)/2,(y0+y1)/2);
    }
  }

  function modeText(m,c){
    if(m==='RED(TEMP HOT)') return '红灯·高温 ×'+c;
    if(m==='GREEN(TEMP COLD)') return '绿灯·低温 ×'+c;
    if(m==='RANDOM(DIST)') return '彩灯·感应 ×'+c;
    return '待机';
  }

  function render(){
    if(!last) return;
    $('temp').textContent = last.valid ? last.temp.toFixed(1) : '--';
    $('hum').textContent  = last.valid ? Math.round(last.hum) : '--';
    $('dist').textContent = (last.dist>0 ? last.dist.toFixed(0)+' cm' : '无目标');
    $('mode').textContent = modeText(last.mode,last.count);
    var up=last.uptime|0;
    $('uptime').textContent = Math.floor(up/60)+' 分 '+(up%60)+' 秒';
    var net = last.sta.connected ? ('已联网 '+last.sta.ip) : ('热点 '+last.ap.ip);
    $('netinfo').textContent = net;
    draw();
  }

  function pad2(n){ return (n<10?'0':'')+n; }
  function hms(){ var d=new Date(); return pad2(d.getHours())+':'+pad2(d.getMinutes())+':'+pad2(d.getSeconds()); }

  var timer=null;
  function schedule(){ clearTimeout(timer); timer=setTimeout(tick,2000); }

  function tick(){
    fetch('/api/data?_='+Date.now(),{cache:'no-store'}).then(function(r){
      if(!r.ok) throw new Error('HTTP '+r.status);
      return r.json();
    }).then(function(d){
      last=d; failCount=0;
      var t=hms();
      $('status').textContent='正常 · '+t;
      $('upd').className='upd';
      $('upd').innerHTML='<i></i>最后更新 '+t+'（每 2 秒自动刷新）';
      render();
    }).catch(function(){
      failCount++;
      $('status').textContent='连接中断('+failCount+')';
      $('upd').className='upd err';
      $('upd').innerHTML='<i></i>刷新失败，重试中…';
    }).then(schedule);
  }
  tick();
  document.addEventListener('visibilitychange',function(){ if(!document.hidden) tick(); });
  window.addEventListener('focus',function(){ tick(); });
  window.addEventListener('resize',draw);

  $('wifiForm').addEventListener('submit',function(e){
    e.preventDefault();
    var ssid=$('ssid').value.trim(), pass=$('pass').value;
    if(!ssid){ $('wifiMsg').textContent='请填写 WiFi 名称'; return; }
    var body='ssid='+encodeURIComponent(ssid)+'&pass='+encodeURIComponent(pass);
    fetch('/api/wifi',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:body})
      .then(function(r){return r.json();}).then(function(d){
        if(d.ok){
          $('wifiMsg').innerHTML='已保存，设备正在重启并连接 <b>'+ssid.replace(/</g,'&lt;')+'</b>…<br>重启后热点仍在，稍等十几秒再刷新本页即可看到联网状态。';
        } else {
          $('wifiMsg').textContent='保存失败：'+(d.msg||'未知错误');
        }
      }).catch(function(){ $('wifiMsg').textContent='请求失败，请重试'; });
  });
})();
</script>
</body>
</html>
)rawliteral";
