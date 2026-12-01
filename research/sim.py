# Copie Python fidèle du JSFX (mêmes formules), pour tester hors REAPER
import numpy as np, math
from numba import njit
def params(glue=50,grit=50,mood=0,tone=50,sr=44100):
    m=mood/100; g=glue/100-0.5; k=grit/100; hi=max(g,0)*2
    lin=lambda a,b:a+(b-a)*m; lg=lambda a,b,t=m:a*(b/a)**t
    P=dict(attms=lg(2.91,0.131),attSms=lg(129.5,90.4),relFms=lg(254.4,189.9),relSms=lg(840.2,796.1),
      rip0=lin(0.018,0.763),thr0=lin(-37.4,-36.1),ratio=lin(28.7,25.0),knee=lin(8.38,8.44),drive0=lin(1.07,7.54),
      bias0=lin(0.497,0.23),bits0=lin(10.5,7.92),crush0=lin(0.93,6.98),B=lin(0.189,0.533),lpf0=lg(2506,2524))
    t=tone/100; lpf=lg(800,P['lpf0'],t*2) if t<0.5 else lg(P['lpf0'],18000,(t-0.5)*2); lpf=min(lpf,0.45*sr)
    thr=P['thr0']-40*g; drive=P['drive0']*2**(2*g); crush=P['crush0']*(1+hi); srmax=10*hi*m*k
    rip=max(min(P['rip0']*2*k+0.05*(k-0.5),0.95),0); bias=min(P['bias0']*2*k,0.6); bits=P['bits0']-6*(k-0.5)
    relstretch=10*hi; inv=0.6*hi*hi; ratio=P['ratio']
    makeup=max(-12-thr,0)*(1-1/ratio)
    return np.array([P['attms'],P['attSms'],P['relFms'],P['relSms'],rip,thr,ratio,P['knee'],drive,bias,bits,crush,P['B'],lpf,srmax,relstretch,inv,makeup,7*m+(-2.2+12.7*m)*hi+(32-17.4*m)*hi*hi,hi])
@njit(cache=True)
def run(x,sr,p):
    attms,attSms,relFms,relSms,rip,thr,ratio,knee,drive,bias,bits,crush,B,lpf,srmax,relstretch,inv,makeup,ogdb,hi=p
    att=math.exp(-1/(attms*1e-3*sr)); attS=math.exp(-1/(attSms*1e-3*sr))
    relF=math.exp(-1/(relFms*1e-3*sr)); relS=math.exp(-1/(relSms*1e-3*sr)); lc=1-math.exp(-2*math.pi*lpf/sr)
    tb=math.tanh(bias); nrm=1-tb*tb; og=10**(ogdb/20)
    n=x.shape[0]; y=np.zeros_like(x); grs=np.zeros(n)
    eF=eS=fF=pL=pR=dxL=dxR=dyL=dyR=lL=lR=hvL=hvR=0.0; hc=0; gr=0.0
    for i in range(n):
        inL=x[i,0]; inR=x[i,1]; d=max(abs(pL),abs(pR))
        if relstretch>0:
            st=1+relstretch*min(gr/20,1.0); rF=math.exp(-1/(relFms*st*1e-3*sr)); rS=math.exp(-1/(relSms*st*1e-3*sr))
        else: rF=relF; rS=relS
        eF = att*eF+(1-att)*d if d>eF else rF*eF+(1-rF)*d
        eS = attS*eS+(1-attS)*d if d>eS else rS*eS+(1-rS)*d
        ed=(1-rip)*max(eF,eS)+rip*d; o=20*math.log10(ed+1e-9)-thr
        if o<-knee/2: gr=0.0
        elif o>knee/2: gr=o*(1-1/ratio)
        else: gr=(1-1/ratio)*(o+knee/2)**2/(2*knee)
        gi=0.0
        if inv>0:
            di=max(abs(inL),abs(inR)); fF = att*fF+(1-att)*di if di>fF else rF*fF+(1-rF)*di
            gi=inv*max(20*math.log10(fF+1e-9)-thr,0.0)
        grs[i]=gr+gi; gain=10**((makeup-gr-gi)/20); dr=drive*(1+B*gr/6); ug=10**(gi/20)
        vL=(math.tanh(min(max(dr*inL*gain+bias,-20),20))-tb)/(dr*nrm); vR=(math.tanh(min(max(dr*inR*gain+bias,-20),20))-tb)/(dr*nrm)
        pL=vL*ug; pR=vR*ug
        a=vL-dxL+0.995*dyL; dxL=vL; dyL=a; lL+=lc*(a-lL)
        b=vR-dxR+0.995*dyR; dxR=vR; dyR=b; lR+=lc*(b-lR)
        amt=min(gr/24,1.0); q=2**(max(bits-crush*amt,3.0)-1); div=1+int(math.floor(srmax*amt))
        if hc<=0:
            sc=(1-hi)+hi*dr*nrm
            hvL=math.floor(lL*sc*q+0.5)/(q*sc); hvR=math.floor(lR*sc*q+0.5)/(q*sc); hc=div
        hc-=1
        y[i,0]=og*hvL; y[i,1]=og*hvR
    return y,grs
