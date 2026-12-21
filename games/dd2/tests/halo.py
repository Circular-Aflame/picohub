"""Run in a disposable directory with fixed.exe and optional baseline gpu.exe."""
from pathlib import Path
import numpy as np, subprocess
w,X=960,1128
y,x=np.ogrid[:w,:X]
def source(offset,slope):
    tx=(x+.5-X*.5)/w*2/.901
    pillar=((abs(tx-offset-slope*(y/w-.5))<.077)&(abs(y/w-.5)<.21))
    p=np.full((w,X,4),255,np.uint8)
    p[:,:,:3]=np.where(pillar,125,80)[:,:,None]
    d=np.where(pillar[::2,::2],.1,.025).astype('float32')
    return p,d
for slope in [0,.45,-.65]:
    for offset,a,b in [(-.14,'color','depth'),(-.115,'after','moved')]:
        p,d=source(offset,slope);p.tofile(a+'.bin');d.tofile(b+'.bin')
    for exe in (['gpu','fixed'] if Path('gpu.exe').is_file() else ['fixed']):
        r=subprocess.run([exe+'.exe',str(w),str(X),'2','0','.15','move'],capture_output=True,timeout=30)
        assert r.returncode==0
        result=[]
        for side,eye in [(-1,'L'),(1,'R')]:
            im=np.fromfile('cut'+eye+'.bin',np.uint8).reshape(w,w,4)[:,:,0].astype(float)
            center=w/2*(1+(-.115+slope*(y/w-.5))*.901-side*(.1745+.032*.901))-.5
            edge=abs(np.arange(w)-center)-w/2*.077*.901
            band=(abs(y/w-.5)<.14)&(abs(edge)>1.5)&(abs(edge)<5.5)
            diff=abs(im-np.where(edge<0,125,80))
            result.append([round(float(diff[band].mean()),3),int((diff[band]>2).sum()),int(band.sum())])
        if exe == 'fixed':
            assert all(mean < .04 and outliers == 0 for mean,outliers,n in result), result
        print(slope,exe,result,flush=True)
