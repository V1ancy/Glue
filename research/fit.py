import numpy as np, scipy.io.wavfile as w, scipy.signal as ss, math, sys, json
from numba import njit
from scipy.optimize import differential_evolution
@njit(cache=True)
def proc(x,sr,p):
    attms,attSms,relFms,relSms,rip,thr,ratio,knee,drive,bias,bits,crush,B,lpf=p
    att=math.exp(-1/(attms*1e-3*sr)); attS=math.exp(-1/(attSms*1e-3*sr))
    relF=math.exp(-1/(relFms*1e-3*sr)); relS=math.exp(-1/(relSms*1e-3*sr))
    lc=1-math.exp(-2*math.pi*lpf/sr)
    tb=math.tanh(bias); norm=1-tb*tb
    makeup=max(-12-thr,0.0)*(1-1/ratio)
    n=x.shape[0]; y=np.zeros_like(x); eF=0.0; eS=0.0; p0=0.0; p1=0.0
    dx0=dx1=dy0=dy1=l0=l1=0.0
    for i in range(n):
        d=max(abs(p0),abs(p1))
        eF = att*eF+(1-att)*d if d>eF else relF*eF+(1-relF)*d
        eS = attS*eS+(1-attS)*d if d>eS else relS*eS+(1-relS)*d
        e=max(eF,eS); ed=(1-rip)*e+rip*d
        o=20*math.log10(ed+1e-9)-thr
        if o< -knee/2: gr=0.0
        elif o>knee/2: gr=o*(1-1/ratio)
        else: gr=(1-1/ratio)*(o+knee/2)**2/(2*knee)
        gain=10**((makeup-gr)/20); dr=drive*(1+B*gr/6)
        v0=(math.tanh(dr*x[i,0]*gain+bias)-tb)/(dr*norm)
        v1=(math.tanh(dr*x[i,1]*gain+bias)-tb)/(dr*norm)
        p0=v0; p1=v1
        a0=v0-dx0+0.995*dy0; dx0=v0; dy0=a0
        a1=v1-dx1+0.995*dy1; dx1=v1; dy1=a1
        l0+=lc*(a0-l0); l1+=lc*(a1-l1)
        q=2**(bits-crush*min(gr/24,1.0)-1)
        y[i,0]=math.floor(l0*q+0.5)/q; y[i,1]=math.floor(l1*q+0.5)/q
    return y
def feats(s,sr):
    m=s.mean(1); a=1-np.exp(-1/(0.010*sr))
    e=np.sqrt(np.maximum(ss.lfilter([a],[1,a-1],m**2),1e-18))[::44]; ed=20*np.log10(e)
    slow=ss.medfilt(ed,51); dyn=np.percentile(slow,95)-np.percentile(slow,10); flut=np.std(ed-slow)
    f,P=ss.welch(m,sr,nperseg=4096)
    pb=P[(f>1000)&(f<5000)]; val=10*np.log10(np.median(pb)/np.percentile(pb,99))
    tilt=10*np.log10(P[(f>2000)&(f<5000)].sum()/P[(f>150)&(f<1000)].sum())
    rms=np.sqrt((m**2).mean()); crest=20*np.log10(np.percentile(np.abs(m),99.95)/rms)
    return np.array([crest,dyn,flut,val,tilt])
W=np.array([1,1.5,3,0.7,1])
def norm(s): return s*(10**(-18/20))/np.sqrt((s.mean(1)**2).mean())
def run(dry,target,sr,tag,maxiter):
    dry=norm(dry); fd=feats(dry,sr); ft=feats(target,sr)
    print(tag,'dry',np.round(fd,2),'target',np.round(ft,2),flush=True)
    def cost(p):
        y=proc(dry,sr,np.array(p))
        if not np.all(np.isfinite(y)) or np.abs(y).max()<1e-4: return 1e9
        return float(np.sum((W*(feats(y,sr)-ft))**2))
    bounds=[(0.1,20),(5,200),(5,300),(50,1500),(0,0.8),(-45,-6),(1.2,30),(2,14),(1,12),(0,0.5),(6,16),(0,8),(0,1),(2500,16000)]
    r=differential_evolution(cost,bounds,maxiter=maxiter,popsize=10,seed=2,polish=False,tol=1e-3)
    y=proc(dry,sr,r.x); print(tag,'fit ',np.round(feats(y,sr),2),'cost',round(r.fun,2),flush=True)
    names=['att_ms','attS_ms','relF_ms','relS_ms','rip','thr','ratio','knee','drive','bias','bits','crush','B','lpf']
    print(tag,json.dumps(dict(zip(names,[round(float(v),3) for v in r.x]))),flush=True)
    np.save(f'p_{tag}.npy',r.x)
    w.write(f'{tag}_fit.wav',sr,(np.clip(y/max(1,np.abs(y).max()),-1,1)*32767).astype(np.int16))
if __name__=='__main__':
    sr,x=w.read('wide.wav'); x=x.astype(np.float64)/32768; t0=170
    if sys.argv[1]=='found':
        run(x[int((199.5-t0)*sr):int((208-t0)*sr)].copy(), x[int((214-t0)*sr):int((232-t0)*sr)], sr,'found',int(sys.argv[2]))
    else:
        sr,x=w.read('bm2.wav'); x=x.astype(np.float64)/32768; t0=250
        run(x[int((256.8-t0)*sr):int((261.3-t0)*sr)].copy(), x[int((262.3-t0)*sr):int((278-t0)*sr)], sr,'bad',int(sys.argv[2]))
