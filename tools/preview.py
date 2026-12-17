"""Render exact firmware UI geometry using a desktop GFX shim; sample data only."""
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
import subprocess,tempfile,sys
import qrcode
root=Path(__file__).resolve().parents[1]
output=Path(sys.argv[1]) if len(sys.argv)>1 else root/'preview';output.mkdir(parents=True,exist_ok=True)
def rgb(c):return (((c>>11)&31)*255//31,((c>>5)&63)*255//63,(c&31)*255//31)
def screen(exe,p,w,h,demo=True):
 im=Image.new('RGB',(w,h));d=ImageDraw.Draw(im);qr=None;hits=[]
 for l in subprocess.check_output([str(exe),str(p),str(w),str(h),'demo' if demo else 'idle'],text=True).splitlines():
  op,*v=l.split();
  if op=='Q':qr=v[0];continue
  a=list(map(int,v));
  if op=='H':
   x,y,ww,hh,act=a;assert x>=0 and y>=0 and x+ww<=w and y+hh<=h,(p,w,h,a);hits.append(a);continue
  col=rgb(a[-1]);a=a[:-1]
  if op=='F':d.rectangle((0,0,w-1,h-1),fill=col)
  elif op in ('R','B'):
   x,y,ww,hh,r=a;d.rounded_rectangle((x,y,x+ww-1,y+hh-1),radius=r,**({'fill':col} if op=='R' else {'outline':col}))
  elif op in ('A','D'):
   x,y,ww,hh=a
   if qr and op=='A' and col==(255,255,255):
    q=qrcode.QRCode(version=6,error_correction=qrcode.constants.ERROR_CORRECT_L,box_size=max(1,ww//49),border=4);q.add_data(qr);q.make(fit=False);im.paste(q.make_image().convert('RGB'),(x,y));qr=None
   else:d.rectangle((x,y,x+ww-1,y+hh-1),**({'fill':col} if op=='A' else {'outline':col}))
  elif op in ('C','O'):
   x,y,r=a;d.ellipse((x-r,y-r,x+r,y+r),**({'fill':col} if op=='C' else {'outline':col}))
  elif op=='L':d.line(a,fill=col)
  elif op=='T':d.polygon(a,fill=col)
 # Touch targets do not overlap.
 for i,(x,y,ww,hh,act) in enumerate(hits):
  for xx,yy,vv,gg,other in hits[i+1:]:
   assert not (max(x,xx)<min(x+ww,xx+vv) and max(y,yy)<min(y+hh,yy+gg)), (p,w,h,act,other)
 return im
with tempfile.TemporaryDirectory() as tmp:
 exe=Path(tmp)/'preview';subprocess.run(['g++','-std=c++17',str(root/'tools/preview.cpp'),'-o',str(exe)],check=True)
 for w,h in [(240,320),(320,240)]:
  for p in range(9):screen(exe,p,w,h)
 home=screen(exe,0,240,320,False);demo=screen(exe,0,240,320);music=screen(exe,1,240,320);settings=screen(exe,3,240,320);web=screen(exe,2,240,320);land=screen(exe,0,320,240);weather=screen(exe,7,240,320)
 home.save(output/'Home-240x320.png')
 canvas=Image.new('RGB',(1120,940),'#edf0f7');d=ImageDraw.Draw(canvas);font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf',18);small=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',14)
 d.text((24,16),'Aura OS 4  /  Kantengeglättete Schrift',font=font,fill='#151b34');d.text((24,44),'Beispieldaten · tatsächliche UI-Zeichenfunktionen · RGB565 · 16 Deckkraftstufen',font=small,fill='#515c76')
 for im,x,y,label in [(home,24,106,'Home · bereit'),(demo,300,106,'Home · Wiedergabe'),(music,576,106,'Musik'),(settings,852,106,'Einstellungen'),(web,24,490,'Web / QR'),(weather,300,490,'Wetter'),(land,576,490,'Querformat')]:
  d.text((x,y-26),label,font=font,fill='#151b34');canvas.paste(im,(x,y));
 canvas=canvas.crop((0,0,1120,835));canvas.save(output/'AuraOS-Display-Vorschau-v4.png')
 print('18 layout checks passed; preview files saved.')
