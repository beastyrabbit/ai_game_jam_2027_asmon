from PIL import Image,ImageOps
def originals():
 a=Image.open('../sets-01-roh.webp');b=Image.open('../sets-11-12-v3-roh.webp')
 edges=[65,345,610,915,1185,1490]
 return [a.crop((x,y,z,t)) for y,t in [(0,475),(500,1000)] for x,z in zip(edges,edges[1:])]+[b.crop((185,0,785,1015)),b.crop((790,0,1300,1015))]
if __name__=='__main__':
 o=Image.new('RGB',(1800,1020),'#e6e2df')
 for j,i in enumerate(originals()):
  i=ImageOps.contain(i,(292,495));o.paste(i,(j%6*300+(300-i.width)//2,j//6*510+(510-i.height)//2))
 o.save('vorlagen.webp',quality=97)
