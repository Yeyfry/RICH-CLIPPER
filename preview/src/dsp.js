/* RICH CLIPPER - DSP de la vista previa. Traduce Source/dsp/ClipCore.h y ClipperEngine.cpp.
   Auto Ceiling es aquí más simple (sin medir picos entre muestras) y el oversampling llega a 4x. */
const toDb=g=>20*Math.log10(Math.max(g,1e-6)),lin=d=>Math.pow(10,d/20);
function makeShape(C,k){const T=[C*(1-.5*k),C*(.85-.75*k),C*(.95-.85*k),C*Math.pow(10,-.6*k)];return{C,T,R:T.map(t=>C-t)};}
function mag(s,k,x){const T=s.T[k];if(x<=T)return x;const R=s.R[k];if(R<1e-9)return s.C;const u=(x-T)/R;
  if(k===0)return u<2?T+R*(u-.25*u*u):s.C;if(k===1)return T+R*Math.tanh(u);
  if(k===2){if(u>=1.875)return s.C;const t=u/1.875,q=t*t;return T+R*t*(15-10*q+3*q*q)*.125;}
  return Math.min(Math.sqrt(T*x),s.C);}
function satOdd(x,C,a){const h=1.5*a,v=x/C;return x*Math.sqrt((1+h)/(1+h*v*v));}
function satEven(x,C,a){const v=Math.min(x*x/(C*C),1);return C*.06*a*v*(1-v);}
class ClipDSP{
  constructor(sr){this.sr=sr;this.p=null;this.s=null;const k=t=>1-Math.exp(-1/(t*sr));
    this.kg={af:k(.01),rf:k(.1),as:k(.3),rs:k(1.2)};this.gf=this.gs=0;this.gdb=0;this.gg=1;this.gst=0;this.w=[1,0,0,0];this.safe=1;this.rel=k(.03);this.rk=k(.3);this.ms=0;
    this.byp=0;this.gate=1;this.hold=0;this.dl=[new Float32Array(4096),new Float32Array(4096)];this.dw=0;this.colN=Math.round(sr*.0075);this.cols=[];this.newCol();this.f=0;this.setOs(2);
    this.m=this.zero();this.e=[[0,0,0],[0,0,0]];}
  zero(){return{l:[0,0],g:[0,0],drive:0};}
  newCol(){this.c={a:1e9,b:-1e9,c:1e9,d:-1e9,g:0};this.cn=0;}
  setOs(f){this.f=f;const N=this.N=32*f,h=this.h=new Float32Array(N+1),fc=.462/f;let sum=0;
    for(let n=0;n<=N;n++){const t=n-N/2,w=.42-.5*Math.cos(2*Math.PI*n/N)+.08*Math.cos(4*Math.PI*n/N);h[n]=(t?Math.sin(2*Math.PI*fc*t)/(Math.PI*t):2*fc)*w;sum+=h[n];}
    for(let n=0;n<=N;n++)h[n]/=sum;this.R=N+9;this.up=[0,1].map(()=>new Float32Array(64));this.dn=[0,1].map(()=>new Float32Array(2*this.R));this.ui=this.di=0;
    this.dc=[0,0];this.vd=[0,0];this.kd=1-Math.exp(-2*Math.PI*8/(this.sr*f));}
  target(){const p=this.p,ce=lin(p.ceiling),go=lin(p.output);return{gi:lin(p.input),ce,kn:p.knee/100,sa:p.sat/100,go,mx:p.wet/100,lk:p.link/100,gl:p.mode&&p.glue?1:0,li:Math.min(1,p.clink?ce*go:ce)};}
  set(p){this.p={...p};if(!this.s)this.s=this.target();}
  take(){const m=this.m;m.rms=Math.sqrt(this.ms);m.glue=this.gdb*this.s.gl;m.cols=this.cols;this.cols=[];this.m=this.zero();return m;}
  process(inp,out,n){const t=this.target(),s=this.s,p=this.p,k=1-Math.exp(-1/(.008*this.sr)),want=p.os?4:2,W=this.w,x=[0,0],d=[0,0],y=[0,0];
    for(let i=0;i<n;i++){
      for(const q in t){s[q]+=(t[q]-s[q])*k;if(Math.abs(t[q]-s[q])<1e-6)s[q]=t[q];}
      for(let c=0;c<4;c++){const g=p.curve===c?1:0;W[c]+=(g-W[c])*k;if(Math.abs(g-W[c])<1e-4)W[c]=g;}
      if(want!==this.f){this.gate-=1/(.006*this.sr);if(this.gate<=0){this.gate=0;this.setOs(want);this.hold=64;}}else if(this.hold)this.hold--;else if(this.gate<1)this.gate=Math.min(1,this.gate+1/(.006*this.sr));
      this.byp+=((p.bypass?1:0)-this.byp)*k;if(Math.abs(this.byp-(p.bypass?1:0))<1e-4)this.byp=p.bypass?1:0;
      const sh=(this.sc!==s.ce||this.sk!==s.kn)?(this.sh=makeShape(this.sc=s.ce,this.sk=s.kn)):this.sh,ce=s.ce,cdb=toDb(ce),f=this.f,N=this.N,H=this.h,R=this.R;
      const clip=m=>{let r=0;for(let c=0;c<4;c++)if(W[c]>0)r+=W[c]*mag(sh,c,m);return Math.min(r,ce);};
      for(let c=0;c<2;c++){const v=inp[c][i]||0;this.up[c][this.ui]=v;this.dl[c][this.dw]=v;}
      let gp=0;const C=this.c;
      for(let j=0;j<f;j++){let pk=0;
        for(let c=0;c<2;c++){let v=0;const u=this.up[c];for(let q=j,r=this.ui;q<=N;q+=f){v+=H[q]*u[r];r=(r+63)&63;}x[c]=v*f;let z=x[c]*s.gi;
          if(s.sa>0){const e=satEven(z,ce,s.sa);this.dc[c]+=(e-this.dc[c])*this.kd;z=satOdd(z,ce,s.sa)+e-this.dc[c];}d[c]=z;pk=Math.max(pk,Math.abs(z));}
        const lk=pk>1e-9?clip(pk)/pk:1;
        for(let c=0;c<2;c++){const a=Math.abs(d[c]);let g=lk;if(s.lk<1&&a>1e-9)g+=(clip(a)/a-lk)*(1-s.lk);y[c]=d[c]*g;
          if(a>1e-4&&g<.9999){const r=1-g;if(r>this.m.g[c])this.m.g[c]=r;if(r>C.g)C.g=r;}
          if(d[c]<C.a)C.a=d[c];if(d[c]>C.b)C.b=d[c];if(y[c]<C.c)C.c=y[c];if(y[c]>C.d)C.d=y[c];}
        if(pk>this.m.drive)this.m.drive=pk;
        if(s.gl>0){gp=Math.max(gp,Math.abs(y[0]),Math.abs(y[1]));this.gg+=this.gst;for(let c=0;c<2;c++){const v=y[c]/ce,q=v*v;this.vd[c]+=(q-this.vd[c])*this.kd;const w=Math.max(-ce,Math.min(ce,y[c]*this.gg+.0015*ce*(q-this.vd[c])));y[c]+=(w-y[c])*s.gl;}}
        for(let c=0;c<2;c++){const o=x[c]+(y[c]*s.go-x[c])*s.mx,q=(this.di+j)%R;this.dn[c][q]=o;this.dn[c][q+R]=o;}}
      if(s.gl>0){const o=toDb(gp)-(cdb-10);let w=o>3?o:o>-3?(o+3)*(o+3)/12:0;w=1-Math.exp(-w*.75);const g=this.kg;this.gf+=(w-this.gf)*(w>this.gf?g.af:g.rf);this.gs+=(w-this.gs)*(w>this.gs?g.as:g.rs);this.gdb=Math.max(this.gf,this.gs);this.gst=(lin(-this.gdb)-this.gg)/f;}
      else{this.gf=this.gs=this.gdb=this.gst=0;this.gg=1;}
      const b=this.di%R+R;let top=0;for(let c=0;c<2;c++){let v=0;const D=this.dn[c];for(let q=0;q<=N;q++)v+=H[q]*D[b-q];y[c]=v;top=Math.max(top,Math.abs(v));}
      if(p.auto){this.safe+=(1-this.safe)*this.rel;if(top*this.safe>s.li)this.safe=s.li/top;y[0]*=this.safe;y[1]*=this.safe;}else this.safe=1;
      let pw=0;for(let c=0;c<2;c++){let v=y[c];if(p.dither){const q=p.bits?8388608:32768,e=this.e[c],fb=p.shape===1?.9*e[0]:p.shape===2?1.6*e[0]-.9*e[1]+.2*e[2]:0,a=v*q-fb,r=Math.floor(a+Math.random()+Math.random()-.5);e[2]=e[1];e[1]=e[0];e[0]=r-a;v=r/q;}
        const dr=this.dl[c][(this.dw-32+4096)&4095];v=(v+(dr-v)*this.byp)*this.gate;out[c][i]=v;const a=Math.abs(v);if(a>this.m.l[c])this.m.l[c]=a;pw+=v*v;}
      this.ms+=(pw/2-this.ms)*this.rk;this.dw=(this.dw+1)&4095;this.ui=(this.ui+1)&63;this.di=(this.di+f)%R;
      if(++this.cn>=this.colN){C.g=-toDb(1-Math.min(C.g,.9999));this.cols.push(C);if(this.cols.length>600)this.cols.shift();this.newCol();}
    }}
}
