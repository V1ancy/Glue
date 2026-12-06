# DVIANCE Glue v3 — simulation de référence (mêmes formules que le C++ et le JSFX)
# Mood 0 = Clean, 50 = Found (Lost + Found), 100 = Bad Mood.
import numpy as np, math
from numba import njit

QF=[-31.483,0.658,2.018,36.168,0.061,0.316,3.019,0.293,1.208,0.023,11.473,0.53,2121.074,1.536]
QB=[-12.63,0.979,5.657,55.117,2.171,1.504,4.9,0.454,11.043,0.009,7.999,5.355,2259.905,39.953]
MOODS=[0,25,50,75,100]; GLUES=[0,25,50,75,100]
CT=[[1.9, 7.8, 21.7, 22.4, 30.0], [2.8, 8.3, 21.1, 21.4, 30.0], [3.0, 7.2, 12.7, 22.7, 30.0], [1.8, 0.4, -1.3, 2.1, 6.6], [1.8, -0.8, 5.6, 7.9, 10.1]]  # compensation (dB), plafonnée à 30 ; lignes Clean recalées sur 3 sources

def comp_db(mood,glue,CT=None):
    CT=CT if CT is not None else globals()['CT']
    mi=min(mood/25,3.999); i=int(mi); fm=mi-i
    gi=min(glue/25,3.999); j=int(gi); fg=gi-j
    a=CT[i][j]+(CT[i][j+1]-CT[i][j])*fg; b=CT[i+1][j]+(CT[i+1][j+1]-CT[i+1][j])*fg
    return a+(b-a)*fm

def lerp(a,b,t): return a+(b-a)*t
def lerpl(a,b,t): return a*(b/a)**t

def params(glue=50,grit=0,mood=50,tone=50,physics=30,sag=0,spread=70,sr=44100,CT=None):
    c=max(0.0,1-mood/50)          # part de Clean
    m=max(0.0,(mood-50)/50)       # Found -> Bad
    g=glue/100-0.5; k=grit/100; hi=max(g,0)*2
    gf=min(glue/50,1.0)**2.5      # le grain arrive progressivement avec Glue
    L=lambda i:QF[i]+(QB[i]-QF[i])*m; G=lambda i:QF[i]*(QB[i]/QF[i])**m
    # --- chemin Glue (Found/Bad)
    thrG=L(0)-40*min(g,0)-10*hi
    slG=L(1)+(1.2-L(1))*hi
    attG=G(2); relG=G(3)*(1+hi)
    satG=L(4)*(1-hi)+0.5*hi; memG=L(5)*(1-hi)+0.5*hi; memsG=G(6)
    ripG=min(L(7)*gf*(1+0.3*k),0.6)            # ondulation du détecteur propre au mode, Grit en ajoute
    drG=(1+(G(8)-1)*gf)*2**(1.5*max(g,0))
    biasG=min(max(L(9),0.03)*2,0.6)*gf      # asymétrie propre au mode (ne dépend plus de Grit)
    bitsG=16-(16-L(10))*gf                  # résolution propre au mode (Grit n'ajoute plus de bruit)
    crG=L(11)*gf*(1+0.5*hi)
    lpG=G(12); mkG=L(13)*gf
    # --- chemin Clean (VCA : feedback 2:1 -> 10:1, limitation vers midi, puis feedforward)
    # Glue = Dynamics : 0 -> 1:1, 25 -> 2:1, 50 -> limiteur feedback, 75 -> feedforward, >75 -> sag
    dyn=glue/100; lo=min(dyn*2,1.0); ffm=min(max((glue-50)/25,0.0),1.0); sgc=max((glue-75)/25,0.0)
    ripC=1-ffm
    slC=(9*lo**3.2 if ffm<=0 else 1/(1-ripC+ripC/9))+3*sgc**1.5
    thrC=-10-20*lo
    attC=1.0; relC=30.0; satC=0.0; memC=0.0; memsC=1.0
    drC=0.3; biasC=0.0; bitsC=24.0; crC=0.0; lpC=18000.0; mkC=0.0
    # chemin audio commun (interpolé) ; les détecteurs Glue et Clean restent séparés et leurs réductions de gain
    # sont mélangées (fondu entre deux vrais compresseurs plutôt que mélange de paramètres incompatibles)
    drive=lerpl(drG,drC,c); bias=lerp(biasG,biasC,c); bits=lerp(bitsG,bitsC,c); crush=lerp(crG,crC,c)
    lpf0=lerpl(lpG,lpC,c); makeup=lerp(mkG,mkC,c); hiE=hi*(1-c)
    t=tone/100; lpf=lpf0*(800/lpf0)**(1-2*t) if t<0.5 else lpf0*(18000/lpf0)**(2*t-1); lpf=min(lpf,0.45*sr)
    # Grit (pré) : saturation avant le compresseur ; douce et symétrique en Clean, asymétrique en Found/Bad
    gdrv=1+6*k**1.5; gasym=0.25*k*(1-c)
    ph=physics/100; sg=sag/100; sp=spread/100
    wg=comp_db(mood,glue,CT)+sg*5.0   # Sag compensé en volume
    tauC=0.25*c                 # release exponentiel (s) en Clean
    hthr=-55.0                  # seuil du maintien (dBFS, crête)
    crest=lerp(18.0,9.0,c)      # limiteur : discret en Found/Bad, plus présent en Clean
    dts=1.0*c                   # lissage du détecteur (ms) : seulement en Clean
    return np.array([thrG,slG,attG,relG,satG,memG,memsG,ripG,drive,bias,bits,crush,lpf,makeup,hiE,wg,
                     ph,2+6*ph,1-0.92*ph,sg,sp,crest,1.0,hthr,0.25,k,gdrv,gasym,3.0*c,
                     c,thrC,slC,attC,relC,ripC])

@njit(cache=True)
def run(x,sr,p):
    (thr,slope,attms,rel,satk,memk,mems,rip,drive,bias,bits,crush,lpf,makeup,hi,wgdb,
     ph,sfreq,zeta,sg,sp,crest,dts,hthr,tauC,kg,gdrv,gasym,gsms,
     cm,thrC,slC,attCms,relC,ripC)=p
    memc=1-math.exp(-1/(mems*sr)); lc=1-math.exp(-2*math.pi*lpf/sr)
    tb=math.tanh(bias); nrm=1-tb*tb; wg=10**(wgdb/20)
    sa=1-math.exp(-1/(0.02*sr)); srl=1-math.exp(-1/(0.25*sr)); slc=1-math.exp(-1/(3.0*sr))
    oa=1-math.exp(-1/(0.005*sr)); orl=1-math.exp(-1/(0.08*sr))
    ga=1-math.exp(-1/(0.001*sr)); grl=1-math.exp(-1/(0.08*sr))
    la=1-math.exp(-1/(0.0002*sr)); lrl=1-math.exp(-1/(0.06*sr)); lrm=1-math.exp(-1/(0.3*sr))
    # décalages gauche/droite (Spread)
    fa=np.array([1-0.1*sp,1+0.1*sp]); fr=np.array([1+0.15*sp,1-0.15*sp]); fw=np.array([1+0.12*sp,1-0.12*sp])
    att=np.zeros(2); rl=np.zeros(2); w=np.zeros(2)
    attC=np.zeros(2); rlC=np.zeros(2)
    for c in range(2):
        att[c]=1-math.exp(-1/(attms*fa[c]*1e-3*sr)); rl[c]=rel*fr[c]; w[c]=2*math.pi*sfreq*fw[c]
        attC[c]=1-math.exp(-1/(attCms*fa[c]*1e-3*sr)); rlC[c]=relC*fr[c]
    cdbC=np.full(2,-120.0); ps=np.zeros(2); idbC=np.zeros(2); odbS=np.zeros(2); grG=np.zeros(2); grC=np.zeros(2)
    n=x.shape[0]; y=np.zeros_like(x); grs=np.zeros(n)
    cdb=np.full(2,-120.0); mem=np.zeros(2); sy=np.zeros(2); sv=np.zeros(2); p=np.zeros(2)
    dx=np.zeros(2); dy=np.zeros(2); lp=np.zeros(2); v=np.zeros(2); ge=np.zeros(2); idbc=np.zeros(2); odbc=np.zeros(2)
    dk=1-math.exp(-1/(dts*1e-3*sr)) if dts>0 else 1.0; pw=np.zeros(4)
    senv=-60.0; slong=-60.0; oenv=0.0; genv=-120.0; lenv=0.0; lrms=0.0
    gtb=math.tanh(gasym); gnrm=gdrv*(1-gtb*gtb); xs=np.zeros(2)
    gk=1-math.exp(-1/(gsms*1e-3*sr)) if gsms>0 else 1.0; gsm=np.zeros(2)
    nwin=max(int(0.06*sr),1); nbuf=nwin; sbuf=np.zeros((2,nbuf)); ssum=np.zeros(2); bpos=0
    lmean=np.zeros(2); limean=np.zeros(2); lmc=1-math.exp(-1/(8.0*sr))
    sph=0.0; sinc=2*math.pi*6.5/sr;
    for i in range(n):
        for c in range(2):
            xs[c]=(math.tanh(gdrv*x[i,c]+gasym)-gtb)/gnrm if kg>0 else x[i,c]
        for c in range(2):
            idbc[c]=10*math.log10(xs[c]*xs[c]+1e-18)                    # détecteur Glue : instantané
            odbc[c]=20*math.log10(abs(p[c])+1e-9)+makeup
            if cm>0:
                pw[c]+=dk*(xs[c]*xs[c]-pw[c])                             # détecteur Clean : RMS 1 ms
                idbC[c]=10*math.log10(pw[c]+1e-18)+3.0
                odbS[c]=20*math.log10(abs(ps[c])+1e-9)+makeup              # boucle feedback sur le signal sans ressort
        idb=max(idbc[0],idbc[1]); odb=max(odbc[0],odbc[1])
        idbCm=max(idbC[0],idbC[1]); odbSm=max(odbS[0],odbS[1])
        # Sag (commun)
        sidb=max(idb,-60.0)
        senv+=(sidb-senv)*(sa if sidb>senv else srl)
        slong+=slc*(sidb-slong)
        # Gate discret contre le souffle (commun)
        genv+=(idb-genv)*(ga if idb>genv else grl)
        hold=min(max((genv-hthr)/10,0.0),1.0)   # dans le silence, le gain arrête de remonter
        for c in range(2):
            gr=0.0
            if cm<1:   # compresseur Glue (Found/Bad)
                xi=(1-sp)*idb+sp*idbc[c]; xo=(1-sp)*odb+sp*odbc[c]
                xdb=(1-rip)*xi+rip*xo
                if xdb>cdb[c]: cdb[c]+=(xdb-cdb[c])*att[c]
                else:
                    over=max(cdb[c]-thr,0.0)
                    rate=rl[c]/((1+satk*over/10)*(1+memk*mem[c]))*hold
                    cdb[c]=max(cdb[c]-rate/sr,xdb)
                grG[c]=min(max(cdb[c]-thr,0.0)*slope,60.0)
                mem[c]+=memc*(min(grG[c]/20,1.0)-mem[c])
            if cm>0:   # compresseur Clean (VCA)
                xi=(1-sp)*idbCm+sp*idbC[c]; xo=(1-sp)*odbSm+sp*odbS[c]
                xdb=(1-ripC)*xi+ripC*xo
                if xdb>cdbC[c]: cdbC[c]+=(xdb-cdbC[c])*attC[c]
                else:
                    over=max(cdbC[c]-thrC,0.0)
                    rate=(rlC[c]+over/tauC)*hold
                    cdbC[c]=max(cdbC[c]-rate/sr,xdb)
                grC[c]=min(max(cdbC[c]-thrC,0.0)*slC,60.0)
            gr=(1-cm)*grG[c]+cm*grC[c]
            if cm>0:
                ps[c]=(math.tanh(min(max(drive*xs[c]*10**((makeup-gr)/20)+bias,-20.0),20.0))-tb)/(drive*nrm)
            tgt=gr
            if ph>0:
                if cm>0 and tgt>sy[c]:            # en Clean, le ressort suit les attaques et ne rebondit qu'au release
                    sy[c]+=cm*(tgt-sy[c])
                    if sv[c]<0: sv[c]*=1-cm
                acc=w[c]*w[c]*(tgt-sy[c])-2*zeta*w[c]*sv[c]; sv[c]+=acc/sr; sy[c]+=sv[c]/sr
                g2=max(sy[c],-6.0)
            else:
                sy[c]=tgt; sv[c]=0.0; g2=tgt
            gsm[c]+=gk*(g2-gsm[c])                   # lissage du gain (Clean) : pas de distorsion par ondulation
            ge[c]=gsm[c]
            gain=10**((makeup-ge[c])/20)
            v[c]=(math.tanh(min(max(drive*xs[c]*gain+bias,-20.0),20.0))-tb)/(drive*nrm)
            p[c]=v[c]
        grs[i]=max(ge[0],ge[1])
        # Sag façon PowerSag (Airwindows, MIT) : réservoir sur fenêtre glissante ; plein, il épaissit la forme
        # d'onde (sinus) ; vidé par un jeu plus fort que la moyenne, il l'affame (1 - cos) et le volume s'effondre
        if sg>0:
            for c in range(2):
                ai=abs(xs[c]); av=abs(v[c])
                ssum[c]+=ai-sbuf[c,bpos]; sbuf[c,bpos]=ai     # réservoir : ce que l'on joue (avant compression)
                limean[c]+=lmc*(ai-limean[c])
                lmean[c]+=lmc*(av-lmean[c])
                short=max(ssum[c],0.0)/nwin
                ctrl=sg*short/(limean[c]+1e-9)
                clampg=1.0
                if ctrl>1.0:
                    clampg=max(1.0-(ctrl-1.0)*1.5,0.25); ctrl=1.0
                thick=(1.0-ctrl)*2.0-1.0; o=abs(thick)
                scl=3.0*lmean[c]+1e-9
                b=min(av/scl,1.57079633)
                shaped=(math.sin(b) if thick>0 else 1.0-math.cos(b))*scl
                v[c]=(v[c]*(1-o)+math.copysign(shaped,v[c])*o)*clampg
            bpos=(bpos+1)%nbuf
        q=2**(max(bits-crush*min(max(ge[0],ge[1])/24,1.0),3.0)-1); sc=(1-hi)+hi*drive*nrm
        o0=0.0; o1=0.0
        for c in range(2):
            a=v[c]-dx[c]+0.995*dy[c]; dx[c]=v[c]; dy[c]=a; lp[c]+=lc*(a-lp[c])
            hv=wg*math.floor(lp[c]*sc*q+0.5)/(q*sc)
            if c==0: o0=hv
            else: o1=hv
        # Limiteur de sortie : plafond = niveau moyen + crest, jamais au-dessus de -0.5 dBFS
        pk=max(abs(o0),abs(o1)); lrms+=lrm*(pk*pk-lrms)
        ceil=min(math.sqrt(lrms)*10**(crest/20),10**(-0.5/20)); ceil=max(ceil,1e-6)
        need=pk/ceil
        lenv+=(need-lenv)*(la if need>lenv else lrl)
        lg=1.0/lenv if lenv>1.0 else 1.0
        y[i,0]=o0*lg; y[i,1]=o1*lg
    return y,grs
