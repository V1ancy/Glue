import numpy as np, math
from numba import njit
# Modèle "pompe" : condensateur façon Level-Loc (charge rapide, décharge lente en dB/s,
# ralentie quand il est saturé et par une mémoire de quelques secondes) + saturation/grain.
NAMES=['thr','slope','att_ms','rel_dbps','sat_k','mem_k','mem_s','rip','drive','bias','bits','crush','lpf','makeup']
@njit(cache=True)
def proc(x,sr,p):
    thr,slope,attms,reldbps,satk,memk,mems,rip,drive,bias,bits,crush,lpf,makeup=p
    att=1-math.exp(-1/(attms*1e-3*sr)); memc=1-math.exp(-1/(mems*sr))
    lc=1-math.exp(-2*math.pi*lpf/sr); tb=math.tanh(bias); nrm=1-tb*tb
    n=x.shape[0]; y=np.zeros_like(x); grs=np.zeros(n)
    cdb=-120.0; mem=0.0; pL=0.0; pR=0.0; dxL=dxR=dyL=dyR=lL=lR=0.0
    for i in range(n):
        di=max(abs(x[i,0]),abs(x[i,1])); idb=20*math.log10(di+1e-9)
        # mélange : une part du détecteur suit la sortie (grain), le reste l'entrée (pompe)
        do=max(abs(pL),abs(pR)); odb=20*math.log10(do+1e-9)+makeup
        xdb=(1-rip)*idb+rip*odb
        if xdb>cdb: cdb+= (xdb-cdb)*att
        else:
            over=max(cdb-thr,0.0)
            rate=reldbps/((1+satk*over/10)*(1+memk*mem))
            cdb=max(cdb-rate/sr,xdb)
        gr=max(cdb-thr,0.0)*slope
        mem+=memc*(min(gr/20,1.0)-mem)
        grs[i]=gr
        gain=10**((makeup-gr)/20); dr=drive
        vL=(math.tanh(min(max(dr*x[i,0]*gain+bias,-20),20))-tb)/(dr*nrm)
        vR=(math.tanh(min(max(dr*x[i,1]*gain+bias,-20),20))-tb)/(dr*nrm)
        pL=vL; pR=vR
        a=vL-dxL+0.995*dyL; dxL=vL; dyL=a; lL+=lc*(a-lL)
        b=vR-dxR+0.995*dyR; dxR=vR; dyR=b; lR+=lc*(b-lR)
        q=2**(max(bits-crush*min(gr/24,1.0),3.0)-1)
        y[i,0]=math.floor(lL*q+0.5)/q; y[i,1]=math.floor(lR*q+0.5)/q
    return y,grs
