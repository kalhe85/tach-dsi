#!/usr/bin/env python3
"""Sinh source/assets.c + assets.h từ font, sticker, icon.
Chỉ cần chạy lại khi đổi hình (cần Pillow, numpy và Node + Playwright/Chromium)."""
import json,os,subprocess,sys,base64,io
import numpy as np
from PIL import Image,ImageDraw,ImageFont,ImageFilter
H=os.path.dirname(os.path.abspath(__file__)); ROOT=os.path.dirname(H)
sys.path.insert(0,H)
from stickers import S
from icons import I
FONT=f"{H}/fonts/Baloo2.ttf"
SS=128; IC=20
def render(items):
    """items: {name:(w,svg)} -> {name:PIL RGBA}, vẽ bằng Chromium."""
    fb=base64.b64encode(open(FONT,"rb").read()).decode()
    js="""const {chromium}=require('playwright');(async()=>{const it=JSON.parse(require('fs').readFileSync(0));
    const b=await chromium.launch();const p=await b.newPage({deviceScaleFactor:1,viewport:{width:600,height:600}});const o={};
    await p.setContent(`<style>@font-face{font-family:Baloo2;font-weight:400 800;src:url(data:font/ttf;base64,${it.font})}body{margin:0;background:transparent}svg{display:block}</style><span style="font-family:Baloo2;font-weight:800">yêu</span>`);
    await p.evaluate(()=>document.fonts.ready);
    for(const [n,[px,vb,svg]] of Object.entries(it.items)){await p.evaluate(([px,vb,svg])=>{document.body.innerHTML=`<svg xmlns="http://www.w3.org/2000/svg" width="${px}" height="${px}" viewBox="${vb}">${svg}</svg>`},[px,vb,svg]);
    o[n]=(await p.screenshot({omitBackground:true,clip:{x:0,y:0,width:px,height:px}})).toString('base64');}
    await b.close();console.log(JSON.stringify(o));})()"""
    r=subprocess.run(["node","-e",js],input=json.dumps({"font":fb,"items":items}),text=True,capture_output=True)
    if r.returncode: sys.exit(r.stderr)
    return {k:Image.open(io.BytesIO(base64.b64decode(v))).convert("RGBA") for k,v in json.loads(r.stdout).items()}
out=[]; hdr=[]
def emit(name,arr,ty="u8"):
    a=np.asarray(arr).ravel(); out.append(f"const {ty} {name}[{len(a)}] = {{"+",".join(map(str,a.tolist()))+"};")
    hdr.append(f"extern const {ty} {name}[{len(a)}];")
# ---- sticker: 256 màu RGBA ----
raw=render({k:(SS*2,"-8 -8 144 144",v[1]) for k,v in S.items()})
sheet=Image.new("RGBA",(8*SS,4*SS),(90,140,120,255)); names=list(S)
for i,k in enumerate(names):
    im=raw[k]
    if S[k][0]:                                    # viền trắng die-cut
        a=im.getchannel("A").filter(ImageFilter.MaxFilter(11)).filter(ImageFilter.GaussianBlur(1.6))
        base=Image.new("RGBA",im.size,(255,255,255,0)); base.putalpha(a); im=Image.alpha_composite(base,im)
    im=im.resize((SS,SS),Image.LANCZOS)
    arr=np.asarray(im).copy(); arr[arr[...,3]<6]=0; im=Image.fromarray(arr)
    q=im.quantize(256,method=Image.Quantize.FASTOCTREE,dither=Image.Dither.NONE); 
    pal=np.zeros((256,4),np.uint8); p=np.array(q.getpalette("RGBA"),np.uint8).reshape(-1,4); pal[:len(p)]=p
    idx=np.asarray(q); sheet.alpha_composite(Image.fromarray(pal[idx]),((i%8)*SS,(i//8)*SS))
    emit(f"stk_{k}_px",idx); u=pal.astype(np.uint32); emit(f"stk_{k}_pal",u[:,0]|u[:,1]<<8|u[:,2]<<16|u[:,3]<<24,"u32")
sheet.save(f"{ROOT}/assets/stickers.png")
hdr.append(f"#define STICKER_SIZE {SS}\n#define STICKER_COUNT {len(names)}\nextern const u8 *const sticker_px[STICKER_COUNT];\nextern const u32 *const sticker_pal[STICKER_COUNT];")
out.append("const u8 *const sticker_px[]={"+",".join(f"stk_{k}_px" for k in names)+"};\nconst u32 *const sticker_pal[]={"+",".join(f"stk_{k}_pal" for k in names)+"};")
# ---- icon alpha ----
ir=render({k:(IC,"0 0 24 24",v) for k,v in I.items()})
def ia(im):
    a=np.asarray(im).astype(int); return (a[...,3]*(255-a[...,0])//255).astype(np.uint8)
hdr.append(f"#define ICON_SIZE {IC}\nenum {{"+",".join("ICON_"+k.upper() for k in I)+",ICON_COUNT};")
emit("icon_data",np.stack([ia(ir[k]) for k in I]))
# ---- font ----
VN="ÀÁẢÃẠĂẰẮẲẴẶÂẦẤẨẪẬÈÉẺẼẸÊỀẾỂỄỆÌÍỈĨỊÒÓỎÕỌÔỒỐỔỖỘƠỜỚỞỠỢÙÚỦŨỤƯỪỨỬỮỰỲÝỶỸỴĐ"
CH=sorted(set([chr(c) for c in range(32,127)]+list(VN)+list(VN.lower())+list("·×…–°")))
hdr.append("typedef struct { u16 cp; u16 w; s16 ox; u16 adv; u32 off; } Glyph;\ntypedef struct { u16 h, count; const Glyph *g; const u8 *px; } Font;")
def font(name,size,wght,chars):
    F=ImageFont.truetype(FONT,size); F.set_variation_by_axes([wght]); asc,desc=F.getmetrics()
    bb=[F.getbbox(c,anchor="ls") for c in chars]; top=min(b[1] for b in bb); bot=max(b[3] for b in bb); h=bot-top
    data=[];gl=[];off=0
    for c in chars:
        b=F.getbbox(c,anchor="ls"); w=max(0,b[2]-b[0]); im=Image.new("L",(max(w,1),h)); ImageDraw.Draw(im).text((-b[0],-top),c,font=F,fill=255,anchor="ls")
        a=np.asarray(im)[:,:w]; gl.append((ord(c),w,b[0],round(F.getlength(c)),off)); data.append(a.ravel()); off+=a.size
    emit(f"{name}_px",np.concatenate(data)); out.append(f"static const Glyph {name}_g[]={{"+",".join("{%d,%d,%d,%d,%d}"%g for g in gl)+f"}};\nconst Font {name}={{{h},{len(gl)},{name}_g,{name}_px}};"); hdr.append(f"extern const Font {name};"); print(name,h,off)
font("font_s",13,600,CH); font("font_m",18,700,CH); font("font_xl",110,800,sorted("0123456789"))
# ---- icon của ROM ----
g='<rect width="32" height="32" rx="7" fill="#ff5c5c"/><path d="M4 11h6l2.5-4h7L22 11h6v14H4z" fill="#fff6e6"/><circle cx="16" cy="17.5" r="6" fill="#2b2140"/><circle cx="16" cy="17.5" r="3.4" fill="#19b8a6"/><circle cx="25" cy="14" r="1.4" fill="#ffc83d"/>'
im=render({"i":(32,"0 0 32 32",g)})["i"]; bg=Image.new("RGBA",(32,32),(255,0,255,255)); a=im.getchannel("A").point(lambda v:255 if v>127 else 0); bg.paste(im.convert("RGB"),(0,0),a)
q=bg.convert("RGB").quantize(16); ti=np.asarray(q)[0,0]; pal=q.getpalette()[:48]; pal+= [0]*(48-len(pal)); 
ix=np.asarray(q).copy(); ix2=ix.copy(); ix2[ix==ti]=0; ix2[ix==0]=ti if ti else 0
p0=pal[0:3]; pal[0:3]=pal[ti*3:ti*3+3]; pal[ti*3:ti*3+3]=p0
o=Image.fromarray(ix2.astype(np.uint8),"P"); o.putpalette(pal); o.save(f"{ROOT}/assets/icon.png",bits=4,transparency=0); o.save(f"{ROOT}/assets/icon.gif",transparency=0)
open(f"{ROOT}/source/assets.h","w").write("// Tự sinh bởi tools/gen_assets.py — đừng sửa tay.\n#pragma once\n#include <nds/ndstypes.h>\n"+"\n".join(hdr)+"\n")
open(f"{ROOT}/source/assets.c","w").write('// Tự sinh bởi tools/gen_assets.py — đừng sửa tay.\n#include "assets.h"\n'+"\n".join(out)+"\n")
