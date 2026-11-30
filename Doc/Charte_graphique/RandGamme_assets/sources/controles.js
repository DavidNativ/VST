// Mêmes formules que les composants Potard / Curseur / Interrupteur de la maquette
function pol(c,r,deg){const a=(deg-90)*Math.PI/180;return [c+r*Math.cos(a),c+r*Math.sin(a)];}
function knob(n,B,ac,bip){
  const small=B<50,C=Math.round(B*0.72),o=(B-C)/2,c=B/2,rd=B/2-(small?2.6:3.4),ang=-135+270*n,N=small?19:27;
  let dots='';
  for(let i=0;i<N;i++){const a=-135+270*i/(N-1);const lit=bip?((ang>=0&&a>=-0.01&&a<=ang+0.01)||(ang<0&&a<=0.01&&a>=ang-0.01)):a<=ang+0.01;const p=pol(c,rd,a);
    dots+=`<circle cx="${p[0].toFixed(2)}" cy="${p[1].toFixed(2)}" r="${small?1.4:1.8}" fill="${lit?ac:'#9fb4b8'}" fill-opacity="${lit?1:0.16}" style="${lit?'filter: drop-shadow(0 0 2px '+ac+')':''}"/>`;}
  return `<div style="position:relative;width:${B}px;height:${B}px">
<div style="position:absolute;inset:0;border-radius:50%;background:radial-gradient(circle at 50% 50%, #0b0c0d 60%, #17191c 100%);box-shadow:inset 0 1px 2px rgba(0,0,0,0.9), 0 1px 0 rgba(255,255,255,0.06)"></div>
<svg width="${B}" height="${B}" viewBox="0 0 ${B} ${B}" style="position:absolute;inset:0;overflow:visible">${dots}</svg>
<div style="position:absolute;left:${o}px;top:${o}px;width:${C}px;height:${C}px;border-radius:50%;background:radial-gradient(circle at 42% 28%, #43474d 0%, #1b1d20 42%, #0a0b0c 100%);box-shadow:0 5px 10px rgba(0,0,0,0.85), 0 0 0 1px #000, inset 0 1px 1px rgba(255,255,255,0.18), inset 0 -2px 4px rgba(0,0,0,0.6)"></div>
<div style="position:absolute;left:${o}px;top:${o}px;width:${C}px;height:${C}px;transform:rotate(${ang.toFixed(2)}deg)"><div style="position:absolute;left:calc(50% - ${small?1.5:2}px);top:${Math.round(C*0.09)}px;width:${small?3:4}px;height:${Math.round(C*0.2)}px;border-radius:3px;background:${ac};box-shadow:0 0 6px ${ac}"></div></div>
</div>`;}
function knobBase(B){ // fond + couronne éteinte + corps, sans repère (pour un dessin en code)
  return knob(0,B,'#000',false).replace(/fill="#000" fill-opacity="1"[^/]*/,'fill="#9fb4b8" fill-opacity="0.16"').replace(/<div style="position:absolute;left:[^"]*transform:rotate[^"]*">.*?<\/div><\/div>/s,'');}
function faderTicks(pct,ac){const top=6+(1-pct/100)*60;let t='';for(let i=0;i<11;i++){const y=8+i*6,lit=pct>=0&&y+1>=top+7;
  t+=`<div style="position:absolute;left:5px;width:12px;top:${y}px;height:1.5px;border-radius:1px;background:${lit?ac:'#f2f2f2'};opacity:${lit?1:0.55};${lit?'box-shadow:0 0 4px '+ac:''}"></div>`;}return [t,top];}
function fader(pct,ac,parts){const [t,top]=faderTicks(parts==='rail'?-1:pct,ac);
  const track=`<div style="position:absolute;left:0;top:0;width:22px;height:80px;box-sizing:border-box;border-radius:5px;background:linear-gradient(90deg,#0b0b0d,#1c1d20 50%,#0b0b0d);border:1px solid #2c2d31;box-shadow:inset 0 2px 4px rgba(0,0,0,0.9), 0 1px 0 rgba(255,255,255,0.05)">${t}</div>`;
  const thumb=`<div style="position:absolute;left:-2px;top:${(parts==='curseur'?33:top+1).toFixed(1)}px;width:26px;height:14px;box-sizing:border-box;border-radius:3px;background:linear-gradient(#686b71,#25272a 45%,#0f1012);border:1px solid #74777d;box-shadow:0 3px 6px rgba(0,0,0,0.85), inset 0 1px 0 rgba(255,255,255,0.3)"><div style="position:absolute;left:4px;right:4px;top:5px;height:2px;border-radius:1px;background:#d9dce1"></div></div>`;
  return `<div style="position:relative;width:22px;height:80px">${parts==='curseur'?'':track}${parts==='rail'?'':thumb}</div>`;}
function toggle(on,compact){const s=compact?0.6:1,W=30*s,H=60*s,cx=W/2,cy=H/2,L=21*s,lw=6*s,nut=24*s;
  const chrome='linear-gradient(90deg,#45484d,#f5f6f8 42%,#a3a6ab 68%,#3a3c40)';
  return `<div style="position:relative;width:${W}px;height:${H}px">
<div style="position:absolute;left:${cx-nut/2}px;top:${cy-nut/2}px;width:${nut}px;height:${nut}px;border-radius:50%;background:radial-gradient(circle at 38% 32%,#f1f2f4,#9a9da2 40%,#45474b 78%,#2a2b2e);box-shadow:0 3px 6px rgba(0,0,0,0.8), 0 0 0 1px #0b0b0c"><div style="position:absolute;left:30%;top:30%;width:40%;height:40%;border-radius:50%;background:#0a0a0b;box-shadow:inset 0 1px 2px #000"></div></div>
<div style="position:absolute;left:${cx-lw/2}px;top:${on?cy-L:cy}px;width:${lw}px;height:${L}px;border-radius:${3*s}px;background:${chrome};box-shadow:0 2px 3px rgba(0,0,0,0.7)"></div>
<div style="position:absolute;left:${cx-5.5*s}px;top:${on?cy-L-4*s:cy+L-5*s}px;width:${11*s}px;height:${9*s}px;border-radius:50%;background:radial-gradient(circle at 40% 30%,#fff,#b9bcc1 45%,#4a4c50);box-shadow:0 2px 3px rgba(0,0,0,0.7)"></div></div>`;}
function led(on,ac){return `<div style="width:6px;height:6px;border-radius:50%;background:${on?ac:'#2a2c2f'};box-shadow:${on?'0 0 6px '+ac:'inset 0 1px 1px rgba(0,0,0,0.8)'}"></div>`;}
