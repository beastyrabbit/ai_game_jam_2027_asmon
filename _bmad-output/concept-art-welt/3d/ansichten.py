"""Orthogonale Projektionen der gemeinsamen Pflanzenformen, Maße in Metern."""
from math import sin, cos, pi
from pathlib import Path

def build(tree):
    height = 18 if tree else 5.4
    name = 'schirmbaum' if tree else 'segelstaude'
    title = 'Goldener Schirmbaum' if tree else 'Rote Segelstaude'
    out = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1200 650" width="1200" height="650"><rect width="1200" height="650" fill="#faf7ee"/><g fill="#283536" font-family="sans-serif" font-size="17">']
    def label(x,y,t,size=17):
        out.append(f'<text x="{x}" y="{y}" font-size="{size}">{t}</text>')
    label(26,38,title,26)
    label(795,37,'Höhe '+str(height).replace('.',',')+' m   ·   Mensch 1,8 m')
    def draw(cx,base,scale,view,lean=1,spread=1,turn=0,only=''):
        items=[]
        def point(x,y,z):
            a,b=x*cos(turn)-y*sin(turn),x*sin(turn)+y*cos(turn)
            return [(a,-z,b),(b,-z,-a),(a,b,z)][view]
        def line(group,pts,col,w,fill='none'):
            if only and only!=group:return
            p=[point(*v) for v in pts]
            coords=' '.join(f'{cx+x*scale:.1f},{base+y*scale:.1f}' for x,y,d in p)
            items.append((sum(d for x,y,d in p)/len(p),f'<polyline points="{coords}" fill="{fill}" stroke="{col}" stroke-width="{max(.6,w*scale):.2f}" stroke-linejoin="round" stroke-linecap="round"/>'))
        def radial(a,r,h,x=0):
            return x+r*cos(a),r*sin(a),h
        for i in range(1 if only=='root' else 5):
            a=0 if only=='root' else i*2*pi/5+.3
            line('root',[radial(a,r,h) for r,h in [(0,.18),(.09,.15),(.135,.085),(.16,0)]],'#453c35',.024)
        joints=[(0,0,.15),(.025*lean,.015,.39),(.08*lean,.028,.63),(.115*lean,0,.89)] if tree else [(0,0,.15),(.02*lean,0,.38)]
        for i,(p,q) in enumerate(zip(joints,joints[1:])):
            if only=='stem' and i:continue
            line('stem',[p,q],'#303639',.066-.011*i)
            line('stem',[p,tuple(v+.08*(u-v) for u,v in zip(q,p))],'#82674a',.074-.011*i)
        x,_,z=joints[-1]
        for i in range(1 if only=='blade' else (5 if tree else 3)):
            a=(0 if tree else -1.05) if only=='blade' else 2*pi*i/(5 if tree else 3)-pi/2+.24
            if tree:
                pts=[(0,0,z),(.23,-.52,.977),(.42,-.57,.96),(.46,-.27,.99),(.47,0,1),(.46,.29,.98),(.42,.57,.956),(.23,.52,.97)]
                col=['#e8ac3f','#c58428','#f6c65c'][i%3]
                line('pod',[radial(a,.29,.96,x),radial(a,.29,.78,x)],'#795126',.005)
                line('pod',[radial(a,.29,.78,x),radial(a,.29,.735,x)],'#e4a032',.032)
            else:
                h=[1,.87,.79][i]
                pts=[(0,0,z),(.11,-.68,.56),(.22,-.43,h-.09),(.28,.54,h),(.31,.75,h-.14),(.17,.85,.56)]
                col=['#ce393c','#f35b48','#992337'][i]
            poly=[radial(a+b,r*spread,k,x) for r,b,k in pts]
            line('blade',poly+[poly[0]],'#643725',.005,col)
            line('blade',[poly[0],radial(a,.19*spread,.972 if tree else .65,x),poly[4 if tree else 3]],'#633d2c',.008)
        out.extend(s for d,s in sorted(items,key=lambda v:v[0]))
    for j,t in enumerate(['Vorn','Seite','Oben']):
        cx=200+j*400
        label(cx-170,79,t)
        draw(cx,422 if j<2 else 259,316,j)
        if j<2:
            x=cx-126
            out.append(f'<path d="M{cx-170} 426h340" stroke="#998e7c"/><g transform="translate({x} 422) scale({316*1.8/height/100})"><circle cy="-92" r="8"/><path d="M-9-80H9L16-45H11L7-63L10 0H3L0-39L-3 0H-10L-7-63L-11-45H-16Z"/></g>')
    label(26,465,'Einzelteile · freie Größe')
    for j,(g,t) in enumerate([('root','Stelzwurzel'),('stem','Stamm'),('blade','Fächer' if tree else 'Segel')]):
        if g=='root':draw(65,598,516,0,only=g)
        elif g=='stem':draw(267,660,395,0,only=g)
        else:draw(403,545 if tree else 652,215 if tree else 162,2 if tree else 0,only=g)
        label(40+160*j,635,t)
    label(619,465,'Varianten · gleicher Maßstab untereinander')
    for j,(h,l,w,r) in enumerate([(12,-1.3,.88,.4),(18,1,1,0),(26,1.35,1.14,-.4)] if tree else [(3,-2,1.2,.7),(5.4,1,1,0),(7,2,.75,-.4)]):
        draw(690+191*j,607,129*h/(26 if tree else 7),0,l,w,r)
        label(668+191*j,635,str(h).replace('.',',')+' m')
    Path(name,'ansichten.svg').write_text('\n'.join(out+['</g></svg>']))
for tree in [True,False]:build(tree)
