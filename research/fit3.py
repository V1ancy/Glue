import numpy as np, scipy.io.wavfile as w, scipy.signal as ss, sys, json
from scipy.optimize import differential_evolution
from pump_model import proc, NAMES
def feats(s,sr):
    m=s.mean(1); a=1-np.exp(-1/(0.010*sr))
    e=np.sqrt(np.maximum(ss.lfilter([a],[1,a-1],m**2),1e-18))[::44]; ed=20*np.log10(e)
    slow=ss.medfilt(ed,51); dyn=np.percentile(slow,95)-np.percentile(slow,10); flut=np.std(ed-slow)
    f,P=ss.welch(m,sr,nperseg=4096); pb=P[(f>1000)&(f<5000)]
    val=10*np.log10(np.median(pb)/np.percentile(pb,99))
    tilt=10*np.log10(P[(f>2000)&(f<5000)].sum()/P[(f>150)&(f<1000)].sum())
    rms=np.sqrt((m**2).mean()); crest=20*np.log10(np.percentile(np.abs(m),99.95)/rms)
    a3=1-np.exp(-1/(0.03*sr)); e3=20*np.log10(np.sqrt(np.maximum(ss.lfilter([a3],[1,a3-1],m**2),1e-14))[::441]+1e-9)
    b,a2=ss.butter(2,[0.3,4],btype='band',fs=100); pump=np.std(ss.filtfilt(b,a2,e3))
    return np.array([crest,dyn,flut,val,tilt,pump])
W=np.array([0.7,1.0,3,0.6,0.8,3.0])
def nrm(s): return s*10**(-18/20)/np.sqrt((s.mean(1)**2).mean())
B=[(-45,-10),(0.5,1.3),(0.5,8),(2,60),(0,8),(0,6),(0.5,6),(0,0.5),(1,12),(0,0.5),(6,16),(0,8),(2000,16000),(0,40)]
def run(dry,tgt,sr,tag,it):
    dry=nrm(dry); ft=feats(tgt,sr); print(tag,'sec',np.round(feats(dry,sr),2),'cible',np.round(ft,2),flush=True)
    def cost(p):
        y,_=proc(dry,sr,np.array(p))
        if not np.all(np.isfinite(y)) or np.abs(y).max()<1e-4: return 1e9
        return float(np.sum((W*(feats(y,sr)-ft))**2))
    r=differential_evolution(cost,B,maxiter=it,popsize=10,seed=3,polish=False,tol=1e-3)
    y,g=proc(dry,sr,r.x); print(tag,'fit ',np.round(feats(y,sr),2),'coût',round(r.fun,2),flush=True)
    print(tag,json.dumps(dict(zip(NAMES,[round(float(v),3) for v in r.x]))),flush=True)
    np.save(f'q_{tag}.npy',r.x)
    w.write(f'{tag}_pump.wav',sr,(np.clip(y/max(1,np.abs(y).max()),-1,1)*32767).astype(np.int16))
if __name__=='__main__':
    if sys.argv[1]=='found':
        sr,x=w.read('wide.wav'); x=x.astype(float)/32768; t0=170
        run(x[int((199.5-t0)*sr):int((212.8-t0)*sr)].copy(),x[int((214-t0)*sr):int((232-t0)*sr)],sr,'found',int(sys.argv[2]))
    else:
        sr,x=w.read('bm2.wav'); x=x.astype(float)/32768; t0=250
        run(x[int((256.8-t0)*sr):int((261.3-t0)*sr)].copy(),x[int((262.3-t0)*sr):int((278-t0)*sr)],sr,'bad',int(sys.argv[2]))
