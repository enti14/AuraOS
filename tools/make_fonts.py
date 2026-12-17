"""Generate 4-bit grayscale glyph coverage; no external font file on device."""
from PIL import Image,ImageDraw,ImageFont
from pathlib import Path
root=Path(__file__).resolve().parents[1]
fonts=[('Small',11,'DejaVuSans.ttf'),('Body',13,'DejaVuSans.ttf'),('Medium',15,'DejaVuSans-Bold.ttf'),('Title',21,'DejaVuSans-Bold.ttf'),('Large',30,'DejaVuSans-Bold.ttf')]
out=['#pragma once','struct AuraGlyph { uint32_t offset; uint8_t advance,width; };','struct AuraFont { const AuraGlyph* glyph; const uint8_t* bits; uint8_t height; };']
for name,size,fn in fonts:
 f=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/'+fn,size,layout_engine=ImageFont.Layout.BASIC); asc,desc=f.getmetrics(); h=asc+desc; bits=[]; glyph=[]
 for cp in range(32,256):
  ch=chr(cp) if cp not in range(127,160) else ' '; a=max(2,round(f.getlength(ch))); box=f.getbbox(ch); w=max(a,box[2],1); im=Image.new('L',(w,h)); ImageDraw.Draw(im).text((0,0),ch,font=f,fill=255); off=len(bits); vals=[(v*15+127)//255 for v in im.getdata()]; vals += [0]*(len(vals)%2)
  bits.extend((vals[i]<<4)|vals[i+1] for i in range(0,len(vals),2)); glyph.append('{%d,%d,%d}'%(off,a,w))
 out.append('static const AuraGlyph glyph%s[] = {%s};'%(name,','.join(glyph)))
 out.append('static const uint8_t bits%s[] = {\n%s\n};'%(name,',\n'.join(','.join(str(x) for x in bits[i:i+32]) for i in range(0,len(bits),32))))
 out.append('static const AuraFont font%s = {glyph%s,bits%s,%d};'%(name,name,name,h))
(root/'src/ui_fonts.h').write_text('\n'.join(out)+'\n')
