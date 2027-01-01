from PIL import Image,ImageFont,ImageDraw,ImageOps
from vorlage import originals
names=['Landungstrupp','Pfadfinder','Leitplanke','Häutung','Schachtwache','Tiefwasser','Erbstück','Hochamt','Ersthelfer','Blitzfänger','Glutwerk','Gezeitenkrone']
raw=Image.open('roh.webp')
def font(s):return ImageFont.truetype('/usr/share/fonts/truetype/freefont/FreeSansBold.ttf',s)
for b in range(2):
 o=Image.new('RGB',(1260,1040),'#242c30');d=ImageDraw.Draw(o)
 for j in range(6):
  x=132+188*j
  d.text((x+94,30),f'{j+1+6*b:02}',font=font(24),anchor='mm',fill='#efbb73')
  d.text((x+94,59),names[j+b*6],font=font(20),anchor='mm',fill='#fffaee')
 for k,n in enumerate(['Leicht','Mittel','Schwer']):
  y=84+319*k
  d.text((66,y+157),n,font=font(25),anchor='mm',fill='#fffaee')
  for j,(l,r) in enumerate(zip([15,183,345,516,670,855],[183,345,516,670,855,1023])):
   t,h=[(9,260),(261,515),(515,770),(771,1020),(1021,1276),(1276,1536)][3*b+k]
   a=raw.crop((l,t,r,h))
   if (b,j,k)==(0,0,1):a=originals()[0].crop((10,0,274,475))
   a=a.resize((round(a.width*315/a.height),315),Image.Resampling.LANCZOS)
   x=132+188*j
   a=ImageOps.pad(a,(187,315),color=a.getpixel((0,0))) if a.width<187 else ImageOps.fit(a,(187,315),centering=(.5,.5))
   o.paste(a,(x,y))
 o.save(f'vergleich-{b+1}.webp',quality=96)
