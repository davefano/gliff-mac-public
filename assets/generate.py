from PIL import Image,ImageDraw,ImageFilter
import numpy as np, tempfile, subprocess, os
from pathlib import Path
os.chdir(Path(__file__).resolve().parent)
S=3; N=1024*S
x,y=np.ogrid[:N,:N]; x,y=y.T.astype('f')/S,x.T.astype('f')/S
def mask(inset):
 a,b=[np.maximum(abs(z-512)-(184-inset),0)/(228) for z in (x,y)]
 return Image.fromarray(np.uint8((a**2.55+b**2.55<=1)*255))
m=mask(0); base=Image.new('RGBA',(N,N))
def layer(col,alpha,blur=0,dy=0,opacity=1):
 if blur: alpha=alpha.filter(ImageFilter.GaussianBlur(blur*S))
 if opacity!=1: alpha=alpha.point(lambda v:v*opacity)
 l=Image.new('RGBA',base.size,col);l.putalpha(alpha);base.alpha_composite(l,(0,S*dy))
layer('#05072a',m,15,17,.29);layer('#090727',m,4,5,.19)
def glow(a,b,r):return np.exp(-((x-a)**2+(y-b)**2)/r**2)
h=glow(237,104,491);v=glow(836,197,355);u=glow(112,705,336);t=glow(924,880,360)
def gradient(colors):return Image.fromarray(np.stack([np.uint8(np.clip(c,0,255)) for c in colors],axis=2))
bg=gradient([14+116*h+50*v+14*u+1*t,16+97*h+42*v+40*u+26*t,55+204*h+174*v+127*u+39*t]);bg.putalpha(m);base.alpha_composite(bg)
from PIL import ImageChops as C
layer('white',C.subtract(m,mask(3)),opacity=.26); layer('white',C.subtract(m,mask(9)),4,opacity=.12)
def blank():return Image.new('L',base.size)
def rect(im,box,r,c=255):ImageDraw.Draw(im).rounded_rectangle(tuple(i*S for i in box),radius=r*S,fill=c)
g=blank();rect(g,(232,255,792,680),136);rect(g,(316,339,708,596),54,0);rect(g,(665,394,821,482),0,0);rect(g,(505,465,792,546),12);rect(g,(408,724,616,770),23)
p=blank();pts=[(613,537),(842,642),(750,666),(817,751),(764,792),(698,704),(649,786)];ImageDraw.Draw(p).polygon([(a*S,b*S) for a,b in pts],fill=255)
def smooth(im,r):return im.filter(ImageFilter.GaussianBlur(r*S)).point(lambda v:255 if v>=128 else 0)
p=smooth(p,8);g=smooth(g,6);g=C.subtract(g,p.filter(ImageFilter.GaussianBlur(18*S)).point(lambda v:255 if v>=16 else 0));g=smooth(g,5)
layer('#040832',g,16,13,.48);layer('#10134f',g,3,4,.4);layer('#e3eaff',g);layer('white',g,dy=-3)
layer('#020d2a',p,10,9,.55); layer('#33d7bc',p,dy=3);q=glow(630,554,227);fg=gradient([38+124*q,213+53*q,182+55*q]);fg.putalpha(p);base.alpha_composite(fg)
img=base.resize((1024,1024),Image.Resampling.LANCZOS);img.save('GliffMac.png')
with tempfile.TemporaryDirectory() as d:
 path=Path(d)/'GliffMac.iconset';path.mkdir()
 for n in (16,32,128,256,512):
  for k in (1,2):img.resize((n*k,n*k),Image.Resampling.LANCZOS).save(path/f"icon_{n}x{n}{'@2x' if k==2 else ''}.png")
 subprocess.run(['iconutil','-c','icns',str(path),'-o','GliffMac.icns'],check=True)
 out=Path(d)/'test.iconset';subprocess.run(['iconutil','-c','iconset','GliffMac.icns','-o',str(out)],check=True)
 assert all(Image.open(out/f.name).size==Image.open(f).size for f in path.iterdir() if f.suffix=='.png');print(len(list(out.glob('*.png'))),'representations verified')
