import json, os, sys
from playwright.sync_api import sync_playwright
OUT='/home/claude/RandGamme_assets'
JS=open('/home/claude/assets_build/controls.js').read()
ACC={'cyan':'#5cc8ff','vert-eau':'#5fe0c0','rouge':'#ff6b78','neon-cyan':'#3fe9ff','jaune':'#ffe14a'}
FR=101
BASE="<html><head><style>body{margin:0;background:transparent} #s{display:inline-block}</style></head><body><div id='s'></div><script>"+JS+"</script></body></html>"
def strip(page, expr, fw, fh, n, path, scale):
    js="""() => { const s=document.getElementById('s'); let h=''; for(let i=0;i<%d;i++){ const t=i/Math.max(1,%d-1); h+='<div style="width:%dpx;height:%dpx;display:flex;align-items:center;justify-content:center">'+(%s)+'</div>'; } s.innerHTML=h; return s.getBoundingClientRect().height; }""" % (n,n,fw,fh,expr)
    for k in range(3):
        try:
            if page.evaluate("typeof knob") != 'function': page.set_content(BASE)
            hgt=page.evaluate(js)
            assert hgt>0, 'hauteur nulle'
            page.locator('#s').screenshot(path=path, omit_background=True, timeout=20000); return
        except Exception as e:
            print('retry',path,str(e)[:120]); page.set_content(BASE)
    raise RuntimeError(path)
os.makedirs(OUT+'/potards',exist_ok=True); os.makedirs(OUT+'/faders',exist_ok=True); os.makedirs(OUT+'/interrupteurs',exist_ok=True)
manifest=[]
with sync_playwright() as p:
    b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--disable-background-networking','--no-first-run','--disable-sync','--disable-component-update'])
    for scale in (1,2):
        page=b.new_page(device_scale_factor=scale, viewport={'width':400,'height':400})
        suf='' if scale==1 else '@2x'
        for an,ac in ACC.items():
            for B in (40,52,62,76):
                F=B+24
                for bip in (False,True):
                    name=f"potard_{B}_{an}{'_bipolaire' if bip else ''}{suf}.png"
                    strip(page,f"knob(t,{B},'{ac}',{str(bip).lower()})",F,F,FR,f"{OUT}/potards/{name}",scale)
                    if scale==1: manifest.append({'fichier':'potards/'+name,'images':FR,'cadre':[F,F],'diametre':B,'accent':ac,'bipolaire':bip})
            name=f"fader_{an}{suf}.png"
            strip(page,f"fader(t*100,'{ac}')",40,100,FR,f"{OUT}/faders/{name}",scale)
            if scale==1: manifest.append({'fichier':'faders/'+name,'images':FR,'cadre':[40,100],'accent':ac})
            strip(page,f"led(t>0.5,'{ac}')",12,12,2,f"{OUT}/interrupteurs/led_{an}{suf}.png",scale)
        for B in (40,52,62,76):
            strip(page,f"knobBase({B})",B+24,B+24,1,f"{OUT}/potards/potard_{B}_socle{suf}.png",scale)
        strip(page,"fader(0,'#fff','rail')",40,100,1,f"{OUT}/faders/fader_rail{suf}.png",scale)
        strip(page,"fader(0,'#fff','curseur')",40,100,1,f"{OUT}/faders/fader_curseur{suf}.png",scale)
        for comp,(w,h) in (('normal',(46,76)),('compact',(30,50))):
            strip(page,f"toggle(t>0.5,{str(comp=='compact').lower()})",w,h,2,f"{OUT}/interrupteurs/interrupteur_{comp}{suf}.png",scale)
            if scale==1: manifest.append({'fichier':f'interrupteurs/interrupteur_{comp}.png','images':2,'ordre':['off','on'],'cadre':[w,h]})
    b.close()
json.dump(manifest,open(OUT+'/filmstrips.json','w'),ensure_ascii=False,indent=1)
print(len(manifest))
