// Génère les fonds (SVG) et glyphes à partir du code exact de la maquette
const fs=require('fs');
const src=fs.readFileSync(process.argv[2],'utf8');
const js=src.split('data-dc-script')[1].split('>').slice(1).join('>').split('</script>')[0];
global.DCLogic=class{constructor(){this.state={};this.props={}}};
eval(js+';global.C=Component');
const out=process.argv[3]; fs.mkdirSync(out+'/fonds',{recursive:true}); fs.mkdirSync(out+'/glyphes',{recursive:true});
const seed=427;
const cfg=[
 ['randlfo_lorenz_sobre',{theme:'attracteur',attracteur:'lorenz'}],
 ['randlfo_lorenz_psy-neon',{theme:'attracteur',attracteur:'lorenz',psy:'neon'}],
 ['randsynth_aizawa_sobre',{theme:'attracteur',attracteur:'aizawa'}],
 ['randsynth_aizawa_psy-taches',{theme:'attracteur',attracteur:'aizawa',psy:'taches'}],
 ['randguitar_rossler_sobre',{theme:'attracteur',attracteur:'rossler'}],
 ['randguitar_rossler_psy-arcenciel',{theme:'attracteur',attracteur:'rossler',psy:'arcenciel',rayures:true}],
 ['explorations/A_vagues',{theme:'vagues'}],
 ['explorations/B_contours',{theme:'contours'}],
 ['explorations/C_points',{theme:'points'}],
 ['explorations/D_psyche-rayures',{theme:'psyche',rayures:true}],
];
const meta=[];
for(const [name,p] of cfg){
  const c=new C(); c.props=Object.assign({graine:seed,entete:'affiche'},p); const v=c.renderVals();
  let s=`<svg xmlns="http://www.w3.org/2000/svg" width="1000" height="700" viewBox="0 0 1000 700">\n<defs><radialGradient id="vig" cx="50%" cy="55%" r="70%"><stop offset="0.55" stop-color="#000" stop-opacity="0"/><stop offset="1" stop-color="#000" stop-opacity="0.55"/></radialGradient></defs>\n<rect width="1000" height="700" fill="${v.bg}"/>\n`;
  for(const w of v.shapes) s+=`<path d="${w.d}" fill="${w.f}" fill-opacity="${w.fo}" stroke="${w.c}" stroke-width="${w.sw}" stroke-opacity="${w.o}" stroke-linecap="round" stroke-linejoin="round"/>\n`;
  for(const d of v.dots) s+=`<circle cx="${d.x}" cy="${d.y}" r="${d.r}" fill="${d.c}" fill-opacity="${d.o}"/>\n`;
  s+=`<rect width="1000" height="700" fill="url(#vig)"/>\n</svg>\n`;
  fs.mkdirSync(require('path').dirname(out+'/fonds/'+name),{recursive:true});
  fs.writeFileSync(out+'/fonds/'+name+'.svg',s);
  meta.push({name,bg:v.bg,accent:v.accent});
}
for(const k of ['lorenz','rossler','aizawa']){
  const c=new C(); const d=c.glyph(k,seed);
  for(const [suf,col] of [['noir','#141414'],['blanc','#f2eee8']])
    fs.writeFileSync(`${out}/glyphes/glyphe_${k}_${suf}.svg`,`<svg xmlns="http://www.w3.org/2000/svg" width="110" height="44" viewBox="0 0 110 44"><path d="${d}" fill="none" stroke="${col}" stroke-width="1.2" stroke-linejoin="round"/></svg>\n`);
}
fs.writeFileSync(out+'/fonds/couleurs.json',JSON.stringify(meta,null,2));
console.log(JSON.stringify(meta));
