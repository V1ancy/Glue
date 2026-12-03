# Copie Python du JSFX v2 (moteur "pompe"), mêmes formules
import numpy as np, math
from numba import njit
CT=[[2.1, 7.0, 12.5, 19.9, 27.9], [-6.8, -3.7, 1.3, 5.9, 11.5], [1.1, 3.3, 5.0, 8.0, 10.2]]
def comp_db(mood,glue):
    mi=min(mood/50,1.999); i=int(mi); fm=mi-i
    gi=min(glue/25,3.999); j=int(gi); fg=gi-j
    a=CT[i][j]+(CT[i][j+1]-CT[i][j])*fg; b=CT[i+1][j]+(CT[i+1][j+1]-CT[i+1][j])*fg
    return a+(b-a)*fm
QF=[-31.483,0.658,2.018,36.168,0.061,0.316,3.019,0.293,1.208,0.023,11.473,0.53,2121.074,1.536]
QB=[-12.63,0.979,5.657,55.117,2.171,1.504,4.9,0.454,11.043,0.009,7.999,5.355,2259.905,39.953]
def params(glue=50,grit=50,mood=0,tone=50,sr=44100,comp=None):
    m=mood/100; g=glue/100-0.5; k=grit/100; hi=max(g,0)*2
    lin=lambda i:QF[i]+(QB[i]-QF[i])*m; lg=lambda i:QF[i]*(QB[i]/QF[i])**m
    thr0,slope0,att,rel0,sat0,mem0,mems,rip0,drive0,bias0,bits0,crush0,lpf0,mk0=[lin(0),lin(1),lg(2),lg(3),lin(4),lin(5),lg(6),lin(7),lg(8),lin(9),lin(10),lin(11),lg(12),lin(13)]
    t=tone/100; lpf=lpf0*(800/lpf0)**(1-2*t) if t<0.5 else lpf0*(18000/lpf0)**(2*t-1); lpf=min(lpf,0.45*sr)
    thr=thr0-40*min(g,0)-10*hi
    slope=slope0+(1.2-slope0)*hi
    rel=rel0*(1+1.0*hi)
    sat=sat0*(1-hi)+0.5*hi; mem=mem0*(1-hi)+0.5*hi
    drive=drive0*2**(1.5*g)
    crush=crush0*(1+hi)
    rip=min(max(rip0*2*k,0),0.9); bias=min(max(bias0,0.03)*4*k,0.6); bits=bits0-6*(k-0.5)
    makeup=mk0+max(-40*g,0)*0  # Glue < 50 : seuil plus haut, pas de gain ajouté
    wg=comp_db(mood,glue)
    return np.array([thr,slope,att,rel,sat,mem,mems,rip,drive,bias,bits,crush,lpf,makeup,hi,wg])
@njit(cache=True)
def run(x,sr,p):
    thr,slope,attms,reldbps,satk,memk,mems,rip,drive,bias,bits,crush,lpf,makeup,hi,wgdb=p
    att=1-math.exp(-1/(attms*1e-3*sr)); memc=1-math.exp(-1/(mems*sr))
    lc=1-math.exp(-2*math.pi*lpf/sr); tb=math.tanh(bias); nrm=1-tb*tb; wg=10**(wgdb/20)
    n=x.shape[0]; y=np.zeros_like(x); grs=np.zeros(n)
    seed=12345.0; drift=0.0; dtgt=0.0; dcount=0; dper=int(0.5*sr); dsl=1-math.exp(-1/(0.25*sr))
    cdb=-120.0; mem=0.0; pL=0.0; pR=0.0; dxL=dxR=dyL=dyR=lL=lR=0.0
    for i in range(n):
        di=max(abs(x[i,0]),abs(x[i,1])); idb=20*math.log10(di+1e-9)
        do=max(abs(pL),abs(pR)); odb=20*math.log10(do+1e-9)+makeup
        xdb=(1-rip)*idb+rip*odb
        if hi>0:
            if dcount<=0:
                seed=seed*16807.0; seed-=math.floor(seed/2147483647.0)*2147483647.0
                dtgt=seed/2147483647.0*2-1; dcount=dper
            dcount-=1; drift+=dsl*(dtgt-drift)
        if xdb>cdb: cdb+=(xdb-cdb)*att
        else:
            over=max(cdb-thr,0.0)
            rate=reldbps/((1+satk*over/10)*(1+memk*mem))*(1+0.9*hi*drift)
            cdb=max(cdb-rate/sr,xdb)
        gr=max(cdb-thr,0.0)*slope
        mem+=memc*(min(gr/20,1.0)-mem)
        grs[i]=gr
        gain=10**((makeup-gr)/20)
        vL=(math.tanh(min(max(drive*x[i,0]*gain+bias,-20),20))-tb)/(drive*nrm)
        vR=(math.tanh(min(max(drive*x[i,1]*gain+bias,-20),20))-tb)/(drive*nrm)
        pL=vL; pR=vR
        a=vL-dxL+0.995*dyL; dxL=vL; dyL=a; lL+=lc*(a-lL)
        b=vR-dxR+0.995*dyR; dxR=vR; dyR=b; lR+=lc*(b-lR)
        q=2**(max(bits-crush*min(gr/24,1.0),3.0)-1)
        sc=(1-hi)+hi*drive*nrm
        y[i,0]=wg*math.floor(lL*sc*q+0.5)/(q*sc); y[i,1]=wg*math.floor(lR*sc*q+0.5)/(q*sc)
    return y,grs
