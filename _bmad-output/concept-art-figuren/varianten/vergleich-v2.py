from PIL import Image,ImageFont,ImageDraw,ImageOps
names=['Landungstrupp','Pfadfinder','Leitplanke','Häutung','Schachtwache','Tiefwasser','Erbstück','Hochamt','Ersthelfer','Blitzfänger','Glutwerk','Gezeitenkrone']
raw=Image.open('roh-v2.webp').convert('RGB')
W,H=raw.size
xs=[41,282,520,774,1003,1255,1505]
ys=[0,255,510,765,1024]
def font(s):return ImageFont.truetype('/usr/share/fonts/truetype/freefont/FreeSansBold.ttf',s)
for b in range(2):
 old=Image.open(f'vergleich-{b+1}.webp')
 o=Image.new('RGB',(1692,1080),'#242c30');d=ImageDraw.Draw(o)
 for j in range(6):
  x=132+260*j
  d.text((x+130,39),f'{j+1+6*b:02}  {names[j+b*6]}',font=font(24),anchor='mm',fill='#ffebc9')
 for k,n in enumerate(['Leicht','Mittel','Schwer']):
  y=75+335*k
  d.text((66,y+165),n,font=font(25),anchor='mm',fill='#fffaee')
  for j in range(6):
   t=2*b+k//2
   a=old.crop((132+188*j,403,319+188*j,718)) if k==1 else raw.crop((xs[j],ys[t],xs[j+1],ys[t+1]))
   if k!=1:
    a=a.crop(((a.width-210)//2,0,(a.width+210)//2,a.height))
   a=ImageOps.pad(a,(258,331),color=a.getpixel((1,1)))
   o.paste(a,(132+260*j,y))
 o.save(f'vergleich-v2-{b+1}.webp',quality=96)
