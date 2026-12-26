'use strict';
const DEF={input:0,ceiling:-.2,knee:0,curve:0,sat:0,output:0,os:1,hq:1,auto:1,clink:1,dither:0,bits:1,shape:0,wet:100,link:100,mode:0,glue:0,bypass:0};
const PR=[['Init',{}],['Master Hard Clip - Rich Punch',{input:3.5,knee:24,sat:50,output:-.5,dither:1}],['Master Clean Loud',{input:2.5,ceiling:-.3,knee:10,curve:2,sat:10,os:2}],
 ['Master Glue',{input:3,ceiling:-.3,knee:20,curve:2,sat:15,os:2,glue:1,mode:1}],['Mix Bus Safety',{ceiling:-1,os:2}],['Drum Bus Smack',{input:5,ceiling:-.5,knee:30,curve:3,sat:30,output:-1,link:50}],
 ['Kick Hard Edge',{input:4,ceiling:-.3,sat:25,output:-.5,link:0}],['Snare Crack',{input:6,ceiling:-1,knee:15,sat:40,output:-1.5,link:0}],['808 Fat Clip',{input:6,ceiling:-1,knee:55,curve:1,sat:60,output:-2,os:2}],
 ['Vocal Peak Tamer',{input:1,ceiling:-3,knee:45,curve:2,sat:10,os:2}],['Parallel Crush',{input:12,ceiling:-3,knee:40,curve:1,sat:70,os:2,wet:35}]];
let P={...DEF,...PR[1][1]},name=PR[1][0];
const undo=[],redo=[],snap=()=>JSON.stringify([P,name]);
const mark=()=>{const s=snap();if(undo[undo.length-1]!==s)undo.push(s);if(undo.length>100)undo.shift();redo.length=0;};
const back=(a,b)=>{let s;const now=snap();do s=a.pop();while(s===now);if(s){b.push(now);[P,name]=JSON.parse(s);push();}};
const preset=i=>{mark();const mode=PR[i][1].mode||P.mode;P={...DEF,...PR[i][1],mode,bypass:P.bypass};name=PR[i][0];push();};
const step=d=>{const i=PR.findIndex(p=>p[0]===name);preset(i<0?0:(i+d+PR.length)%PR.length);};

/* ---------- temas: los de Source/gui/Skin.cpp ---------- */
const TH=[{text:'#fdeef4',dim:'#eab3c8',value:'#ff9dbf',arc:'#ff7aa8',arc2:'#f864c4',off:'#ff86b055',tick:'#e58fae',ptr:'#ff8fb8',pe:'#c4205f',b0:'#b02456',b1:'#8e1742',be:'#d9628f',l0:'#e23b7f',l1:'#c42464',le:'#ffa3c4',lg:'#ff6fa61c',field:'#3a0a20',ft:'#f6dfe8',
  st:'#e9e2e6',sd:'#c0aab4',grid:'#d14d8666',cu:'#ff4f97',cg:'255,47,134',wave:'#2fa9c1',core:'#4fd6ee',wc:'#1fae5e',wcc:'#3df08c',seg:'#3fd0ea',so:'#35252f',sc:'#ff2f3a',gr:'#45d3ea',num:'#f3eef1',dark:0},
 {text:'#ece6e9',dim:'#a3969d',value:'#ff7fa6',arc:'#ff6f9c',arc2:'#ff4fcb',off:'#a58a9955',tick:'#8d7f87',ptr:'#ff5fa0',pe:'#0000',b0:'#3a2a33',b1:'#2a1f26',be:'#5b4853',l0:'#b42d66',l1:'#8f2350',le:'#ff6aa0',lg:'#ff3f8626',field:'#17100f',ft:'#dcd5d8',
  st:'#dedadc',sd:'#a59ca1',grid:'#a8447055',cu:'#ff8fb4',cg:'255,63,127',wave:'#7f92a0',core:'#bbcad4',wc:'#1c9a55',wcc:'#36e583',seg:'#b4c4cf',so:'#2b2227',sc:'#ff343c',gr:'#ff6f94',num:'#e8eef4',dark:1}];
const W=1248,H=628,OX=48,OY=64,cv=document.getElementById('rack'),g=cv.getContext('2d'),IM={};
const clamp=(v,a,b)=>v<a?a:v>b?b:v,TAU=Math.PI*2;
const skew=Math.log(.5)/Math.log((-5+18)/18);
const lin01={a:v=>v,b:n=>n};
const K={input:{x:150.4,y:259.4,r:45.6,ar:52.4,aw:4.8,t:60,ty:177,vy:325,lo:'-18',hi:'+18',dx:52,ly:307,min:-18,max:18,u:' dB',n:'INPUT GAIN'},
 ceiling:{x:306.2,y:259.4,r:45.6,ar:52.4,aw:4.8,t:60,ty:177,vy:325,lo:'-18',hi:'0',dx:52,ly:307,min:-18,max:0,u:' dB',n:'CEILING',h2:1,skew},
 knee:{x:306.6,y:441.4,r:35.6,ar:42,aw:4.4,t:12,ty:373,vy:497,lo:'0%',hi:'100%',dx:47,ly:483,min:0,max:100,u:'%',n:'SOFT KNEE'},
 sat:{x:306.2,y:587.6,r:22.6,ar:28.2,aw:3.8,t:0,ty:545,vy:625,min:0,max:100,u:'%',n:'SATURATION',sub:'SHAPE',s:1},
 output:{x:1188,y:259.4,r:45.6,ar:52.4,aw:4.8,t:12,ty:177,vy:325,lo:'-18',hi:'+18',dx:50,ly:307,min:-18,max:18,u:' dB',n:'OUTPUT GAIN'},
 wet:{x:1143,y:588,r:22.6,ar:28.2,aw:3.8,t:0,ty:545,vy:625,min:0,max:100,u:'%',n:'WET / DRY',sub:'wet',s:1,h2:1}};
const norm=k=>{const q=K[k],n=(P[k]-q.min)/(q.max-q.min);return q.skew?Math.pow(n,q.skew):n;},fromN=(k,n)=>{const q=K[k];n=clamp(n,0,1);return q.min+(q.max-q.min)*(q.skew?Math.pow(n,1/q.skew):n);};
const fmt=k=>{const q=K[k],v=P[k];if(q.u==='%')return Math.round(v)+'%';const z=Math.abs(v)<.05?0:v;return(z>0?'+':'')+z.toFixed(1)+q.u;};
const OSN=['2x','4x','8x','16x'],SHN=['None','Light','Strong'];
const tg=k=>()=>{mark();P[k]=P[k]?0:1;push();},st=(k,v)=>()=>{mark();P[k]=v;push();};
/* id, x, y, w, h, texto, encendido, acción, px */
const B=[['A',298,93,30,29,()=>'A',()=>!P.mode,st('mode',0),14],['B',332,93,30,29,()=>'B',()=>P.mode,st('mode',1),14],
 ['prev',717,93,26,29,0,0,()=>step(-1)],['next',745,93,26,29,0,0,()=>step(1)],['save',781,93,28,29,0,0,()=>{name='Mi preset '+(PR.length-10);const {mode,bypass,...r}=P;PR.push([name,r]);}],['open',812,93,28,29,0,0,()=>menuPresets()],['menu',850,93,30,29,0,0,()=>popup(850,126,[['Deshacer',()=>back(undo,redo)],['Rehacer',()=>back(redo,undo)],['Volver a Init',()=>preset(0)]])],
 ['hq',903,93,30,29,()=>'HQ',()=>P.hq,tg('hq'),12.5],['osb',942,93,120,29,()=>'OVERSAMPLING: '+OSN[P.os],0,()=>{mark();P.os=(P.os+1)%4;push();},12],['auto',1072,93,90,29,()=>'AUTO CEILING',()=>P.auto,tg('auto'),12.5],['byp',1171,93,58,29,()=>'BYPASS',()=>P.bypass,tg('bypass'),12.5],
 ['gear',1238,93,30,29,0,0,()=>popup(1090,126,[100,50,0].map(v=>[(P.link===v?'✓ ':'')+(v?'Enlace estéreo '+v+' %':'Mono dual'),st('link',v)]))],
 ...['HARD','SOFT','QUINTIC','CLIP'].map((n,i)=>['c'+i,i%2?158.5:78,i<2?561.5:600,70,27,()=>n,()=>P.curve===i,st('curve',i),13]),
 ['glue',121,422,62,27,()=>'GLUE',()=>P.glue,tg('glue'),13],
 ...OSN.map((n,i)=>['o'+i,1110+39.2*i,388,38,27,()=>n,()=>P.os===i,st('os',i),13.5]),
 ['don',1110,463.5,32,24,()=>'On',()=>P.dither,st('dither',1),12.5],['dof',1144,463.5,32,24,()=>'Off',()=>!P.dither,st('dither',0),12.5],['b16',1110,491,32,17,()=>'16-bit',()=>!P.bits,st('bits',0),9.5],['b24',1144,491,32,17,()=>'24-bit',()=>P.bits,st('bits',1),9.5],
 ['shp',1206,463.5,50,24,()=>SHN[P.shape],()=>P.shape&&P.dither,()=>{mark();P.shape=(P.shape+1)%3;push();},12.5]];
const vis=b=>b[0]!=='glue'||P.mode;

/* ---------- dibujo ---------- */
const font=(px,m)=>`${m?500:400} ${px}px RichPanel,Roboto,Arial,sans-serif`;
function tx(s,x,y,px,c,al='center',m=0){g.font=font(px,m);g.textAlign=al;g.textBaseline='alphabetic';g.fillStyle=c;g.fillText(s,x,y+px*.355);}
const rr=(x,y,w,h,r)=>{g.beginPath();g.roundRect(x,y,w,h,r);};
let hover=null,drag=null,down=null,slide=1,glueDb=0,SR=44100;
function btn(b,T){const[id,x,y,w,h,lab,on,,px]=b,l=on&&on();
  if(l)for(const e of[5,3,1.5]){rr(x-e,y-e,w+2*e,h+2*e,4+e);g.fillStyle=T.lg;g.fill();}
  rr(x-1.6,y-1.6,w+3.2,h+3.2,5.6);g.fillStyle=T.dark?'#0000008c':'#00000061';g.fill();
  const q=g.createLinearGradient(0,y,0,y+h);q.addColorStop(0,l?T.l0:T.b0);q.addColorStop(1,l?T.l1:T.b1);rr(x,y,w,h,4);g.fillStyle=q;g.fill();
  if(hover===id){g.fillStyle='#ffffff14';g.fill();}if(down===id){g.fillStyle='#00000040';g.fill();}
  rr(x+.5,y+.5,w-1,h-1,4);g.strokeStyle=(l?T.le:T.be)+'d0';g.lineWidth=1;g.stroke();
  const c=l?'#fff':hover===id?T.text:T.dark?'#d2cacf':'#f6dae5',cx=x+w/2,cy=y+h/2;if(lab)return tx(lab(),cx,cy,px,c,'center',1);
  g.save();g.translate(cx,cy);g.strokeStyle=g.fillStyle=c;g.lineWidth=1.6;g.lineCap=g.lineJoin='round';g.beginPath();
  const L=a=>a.forEach((p,i)=>i?g.lineTo(...p):g.moveTo(...p));
  if(id==='prev')L([[3,-5.5],[-3,0],[3,5.5]]);if(id==='next')L([[-3,-5.5],[3,0],[-3,5.5]]);if(id==='menu')for(const d of[-5,0,5])L([[-7,d],[7,d]]);
  if(id==='save'){L([[-7,-7],[4.5,-7],[7,-4.5],[7,7],[-7,7]]);g.closePath();g.rect(-3.6,-7,6.4,4.4);g.rect(-4,1.2,8,5.8);}
  if(id==='open'){L([[-7.5,6],[-7.5,-6],[-2.5,-6],[-1,-4],[5.5,-4],[5.5,-1.5]]);L([[-7.5,6],[-4.8,-1.5],[8,-1.5],[5.4,6]]);g.closePath();}
  if(id==='gear'){for(let i=0;i<8;i++){g.save();g.rotate(i*Math.PI/4);g.fillRect(-1.9,-8.4,3.8,3.6);g.restore();}g.arc(0,0,6,0,TAU);g.moveTo(2.7,0);g.arc(0,0,2.7,0,TAU,true);g.fill('evenodd');}else g.stroke();g.restore();}
function knob(k,T){const q=K[k],n=norm(k),sw=Math.PI*.75,s=q.r/45.6,at=-sw+2*sw*n,A=(a,b,w,c)=>{if(b-a<.005)return;g.beginPath();g.arc(q.x,q.y,q.ar,a-Math.PI/2,b-Math.PI/2);g.strokeStyle=c;g.lineWidth=w;g.stroke();};
  for(let i=0;q.t&&i<=q.t;i++){const M=i%(q.t/4)===0&&i&&i<q.t,a=-sw+2*sw*i/q.t,r0=q.ar+5.5,r1=r0+(q.t===60?(M?7:4):(M?6.5:4.5));g.globalAlpha=M?1:.62;g.strokeStyle=T.tick;g.lineWidth=M?1.3:1;g.beginPath();g.moveTo(q.x+r0*Math.sin(a),q.y-r0*Math.cos(a));g.lineTo(q.x+r1*Math.sin(a),q.y-r1*Math.cos(a));g.stroke();}g.globalAlpha=1;
  const hue=q.h2?T.arc2:T.arc;A(-sw,sw,q.aw,T.off);for(const w of[4.6,3,2])A(-sw,at,q.aw*w*.62,hue+(T.dark?'21':'12'));A(-sw,at,q.aw,hue);
  g.save();g.translate(q.x,q.y);g.rotate(at);if(T.dark)for(const e of[4,2]){rr((-2.3-e)*s,(-33-e)*s,(4.6+2*e)*s,(16+2*e)*s,3*s);g.fillStyle=T.ptr+'29';g.fill();}else{rr(-2.3*s-1,-33*s-1,4.6*s+2,16*s+2,1.6);g.fillStyle=T.pe;g.fill();}
  rr(-2.3*s,-33*s,4.6*s,16*s,1);g.fillStyle=T.ptr;g.fill();rr(-1.4*s,-41.5*s,2.8*s,5*s,.8);g.fillStyle=T.dark?T.ptr:'#ffd9e6';g.fill();g.restore();
  tx(q.n,q.x,q.ty,q.s?13:14.5,T.text,'center',1);const act=hover===k||drag&&drag.k===k;
  if(q.sub&&!act)tx(q.sub==='wet'?Math.round(P.wet)+'% Wet':q.sub,q.x,q.vy,12,T.dim);else tx(fmt(k),q.x,q.vy,q.s?12:14.5,T.value,'center',1);
  if(q.lo){tx(q.lo,q.x-q.dx,q.ly,12,T.dim);tx(q.hi,q.x+q.dx,q.ly,12,T.dim);}}

const N=537,wave=Array.from({length:N},()=>({a:0,b:0,c:0,d:0,g:0}));let head=0;
const M={l:[-100,-100],r:[0,0],dot:0,pk:-100,pt:0,rms:-100,gr:0,gt:0,hp:-100,hr:-100,hg:0};
function screen(T){const X0=526,X1=1063,py=266.5,px=299,mid=375.5,A=93,C=lin(P.ceiling);
  g.fillStyle=T.grid;for(let i=1;i<=10;i++)g.fillRect(X0+48.9*i-.5,187,1,338);for(let i=0;i<=7;i++)g.fillRect(X0,187+338/7*i-.5,X1-X0,1);g.fillRect(X0-.5,170,1,457);g.fillRect(X0,550.5,388,1);
  g.save();g.beginPath();g.rect(X0,172,X1-X0,352);g.clip();
  const pass=(cut,k,c,a)=>{g.fillStyle=c;g.globalAlpha=a;for(let i=0;i<N;i++){const w=wave[(head+i)%N];if((w.g>.1)!==cut)continue;g.fillRect(X0+i,mid-w.d*A*k,1.02,Math.max(.8,(w.d-w.c)*A*k));}};
  g.fillStyle=T.wcc;g.globalAlpha=.2;for(let i=0;i<N;i++){const w=wave[(head+i)%N];if(w.g<=.1)continue;const t=Math.min(w.b,1.95),l=Math.max(w.a,-1.55);if(t>w.d)g.fillRect(X0+i,mid-t*A,1,(t-w.d)*A);if(l<w.c)g.fillRect(X0+i,mid-w.c*A,1,(w.c-l)*A);}
  pass(false,1,T.wave,.88);pass(true,1,T.wc,.92);pass(false,.62,T.core,.78);pass(true,.62,T.wcc,.85);g.globalAlpha=.55;g.strokeStyle=T.cu;g.lineWidth=1;g.setLineDash([2,2.5]);for(const s of[1,-1]){g.beginPath();g.moveTo(X0,mid-s*C*A);g.lineTo(X1,mid-s*C*A);g.stroke();}g.setLineDash([]);g.globalAlpha=1;g.restore();
  const sh=makeShape(C,P.knee/100),wet=P.bypass?0:P.wet/100,F=x=>549-py*(x+(mag(sh,P.curve,satOdd(x,C,P.sat/100))-x)*wet);
  g.save();g.beginPath();g.rect(X0,172,X1-X0,378);g.clip();g.strokeStyle=T.cu+'80';g.lineWidth=1.1;g.beginPath();g.moveTo(X0,549);g.lineTo(X0+1.355*px,549-1.355*py);g.stroke();
  const xm=(X1-X0)/px;g.beginPath();g.moveTo(X0,549);for(let i=1;i<=260;i++){const x=xm*i/260;g.lineTo(X0+x*px,F(x));}g.lineJoin='round';for(const[w,c]of[[13,`rgba(${T.cg},.12)`],[7,`rgba(${T.cg},.26)`],[3.2,T.cu],[1,'#ffffff59']]){g.lineWidth=w;g.strokeStyle=c;g.stroke();}
  if(M.dot>.01){const x=Math.min(M.dot,xm-.02),a=X0+x*px,b=F(x),c=Math.max(...M.r)>.1?T.wcc:T.cu;for(const[r,k]of[[8,c+'4d'],[5,c],[2.4,'#fff']]){g.fillStyle=k;g.beginPath();g.arc(a,b,r,0,TAU);g.fill();}}g.restore();
  /* medidor: nivel de abajo arriba; en rojo, desde arriba, los dB recortados */
  tx('GR dB',470,190,13,T.sd);for(let d=0;d<=12;d++){const y=211+33*d,o=d%2;g.globalAlpha=o?.35:.8;g.fillStyle=T.sd;g.fillRect(o?446.5:443.5,y-.5,o?3:5,1);g.fillRect(492,y-.5,o?3:5,1);g.globalAlpha=1;if(!o){const s=d?'-'+d:'0';tx(s,440,y,12,T.st,'right');tx(s,500,y,12,T.st,'left');}}
  const pit=396/52;for(let c=0;c<2;c++)for(let i=0;i<52;i++){const db=(i+.5)*12/52,x=c?473:452,y=211+pit*i+1.2,cut=M.r[c]>.1&&(db<=M.r[c]||!i),on=-db<=M.l[c];if(cut||on){const k=cut?T.sc:T.seg;g.fillStyle=k+'33';g.fillRect(x-2,y-1.4,19.5,pit+.2);g.fillStyle=k;g.fillRect(x,y,15.5,pit-2.6);g.fillStyle='#ffffff38';g.fillRect(x,y,15.5,1.4);}else{g.fillStyle=T.so;g.fillRect(x,y,15.5,pit-2.6);}}
  const nu=v=>v<-90?'-inf':(Math.abs(v)<.05?0:v).toFixed(1);
  [['PEAK:',nu(M.pk),543],['RMS:',nu(M.rms),640],['CREST:',(M.pk>-90&&M.rms>-90?Math.max(0,M.pk-M.rms):0).toFixed(1),737],['MAX GR:',nu(-M.gr),826]].forEach(([n,v,x],i)=>{tx(n,x,575,13,T.sd,'left');tx(v+' dB',x,599,19.5,i===3?T.gr:T.num,'left',1);});
  [['PEAK:',nu(M.hp)],['RMS:',nu(M.hr)],['MAX GR:',nu(-M.hg)]].forEach(([n,v],i)=>{tx(n,945,572+18.8*i,12.5,T.sd,'left');tx(v+' dB',1052,572+18.8*i,12.5,i===2?T.gr:T.num,'right',1);});}
const LAT=[[97,109,113,115],[52,54,54,54]];
function paint(){const T=TH[P.mode];g.setTransform(cv.width/W,0,0,cv.height/H,-OX*cv.width/W,-OY*cv.height/H);g.imageSmoothingQuality='high';g.drawImage(P.mode?IM.b:IM.a,OX,OY,W,H);
  const t=(s,x,y)=>tx(s,x,y,13,T.text,'center',1);t('CLIP CURVE',153,545);t('OVERSAMPLING',1188,372);t('DITHER',1143,449);t('SHAPE',1231,449);tx('Noise Shape',1231,499,12,T.dim);t('CEILING LINK',1230,568.5);
  g.beginPath();g.roundRect(397,93,319,29,[5,0,0,5]);g.fillStyle=T.field;g.fill();g.strokeStyle=T.be+'73';g.lineWidth=1;g.stroke();tx('Preset: '+name,409,107.5,15,T.ft,'left');
  for(const b of B)if(vis(b))btn(b,T);for(const k in K)knob(k,T);
  /* ceiling link */rr(1208,582.5,44,22,11);g.fillStyle=T.dark?'#16090f':'#4b0a24';g.fill();g.strokeStyle=T.be+'b3';g.stroke();{const x=1219+22*slide;if(slide>0)for(const r of[14,11.5]){g.fillStyle=T.lg;g.beginPath();g.arc(x,593.5,r,0,TAU);g.fill();}g.fillStyle=slide>.5?'#ff7fb4':T.tick;g.beginPath();g.arc(x,593.5,9.2,0,TAU);g.fill();}
  if(P.mode){tx('VCA BUS COMP',152,407,11,T.dim);for(let i=0;i<5;i++){const v=clamp((glueDb-.2*i)/.18,0,1),x=121+13*i;rr(x,462,10,4,1.2);g.fillStyle='#3f3339';g.fill();if(v>.02){g.globalAlpha=v;g.fillStyle=T.arc;g.fill();g.globalAlpha=1;}}tx('0',121,476,10.5,T.dim,'left');tx('-1 dB',183,476,10.5,T.dim,'right');}
  screen(T);let x=70;const it=(n,v,l)=>{tx(n,x,669.5,12,T.dim,'left');x+=g.measureText(n).width+4;tx(v,x,669.5,12,T.text,'left',1);x+=g.measureText(v).width+14;if(!l){g.fillStyle=T.dim+'66';g.fillRect(x,662,1,15);x+=14;}};
  it('MODE:',P.link?`STEREO LINKED (${P.link}%)`:'DUAL MONO');it('OVERSAMPLING:',`${OSN[P.os]} (${P.hq?'LINEAR PHASE':'LOW LATENCY'})`);it('LATENCY:',LAT[P.hq?0:1][P.os]+' samples',1);tx('RICH AUDIO / THE HEADQUARTERS',1273,669.5,12,T.dim,'right');}

/* ---------- interacción ---------- */
const pos=e=>{const r=cv.getBoundingClientRect();return[(e.clientX-r.left)*W/r.width+OX,(e.clientY-r.top)*H/r.height+OY];};
function hit(x,y){for(const k in K){const q=K[k];if(Math.hypot(x-q.x,y-q.y)<q.ar+8||Math.abs(x-q.x)<40&&Math.abs(y-q.vy)<11)return k;}const pad=e=>B.find(b=>vis(b)&&x>=b[1]-e&&x<=b[1]+b[3]+e&&y>=b[2]-e&&y<=b[2]+b[4]+e);const b=pad(0)||pad(5);if(b)return b[0];
  if(x>1200&&x<1260&&y>576&&y<612)return'clink';if(x>396&&x<716&&y>90&&y<125)return'preset';if(x<240&&y>657)return'link';if(x>418&&x<1064&&y>170&&y<627)return'screen';return null;}
let lt=0,lk='';
cv.addEventListener('pointerdown',e=>{closePop();const[x,y]=pos(e),k=hit(x,y);if(!k)return;const now=performance.now(),dbl=k===lk&&now-lt<320;lt=now;lk=k;
  if(K[k]){mark();cv.setPointerCapture(e.pointerId);if(dbl){P[k]=DEF[k];push();return;}drag={k,x,y,n:norm(k)};}else down=k;});
cv.addEventListener('pointermove',e=>{const[x,y]=pos(e);if(drag){drag.n=clamp(drag.n+((drag.y-y)+(x-drag.x)*.5)/180*(e.shiftKey?.2:1),0,1);drag.x=x;drag.y=y;P[drag.k]=fromN(drag.k,drag.n);push();return;}hover=hit(x,y);cv.style.cursor=K[hover]?'ns-resize':hover?'pointer':'default';});
addEventListener('pointerup',e=>{if(down&&e.target===cv){const k=hit(...pos(e));if(k===down){const b=B.find(b=>b[0]===k);if(b)b[7]();else if(k==='clink')tg('clink')();else if(k==='preset')menuPresets();else if(k==='link')st('link',P.link>75?50:P.link?0:100)();else if(k==='screen'){M.hp=M.hr=-100;M.hg=0;}}}drag=down=null;});
cv.addEventListener('pointercancel',()=>drag=down=null);cv.addEventListener('pointerleave',()=>hover=null);
cv.addEventListener('wheel',e=>{const k=hit(...pos(e));if(K[k]){e.preventDefault();mark();P[k]=fromN(k,norm(k)-Math.sign(e.deltaY)*(e.shiftKey?.004:.018));push();}},{passive:false});
cv.addEventListener('keydown',e=>{if((e.ctrlKey||e.metaKey)&&e.key.toLowerCase()==='z'){e.preventDefault();e.shiftKey?back(redo,undo):back(undo,redo);}});
let pop=null;const closePop=()=>{if(pop){pop.remove();pop=null;}};
function popup(x,y,it){closePop();const d=document.createElement('div');d.className='pop';d.style.left=(x-OX)/W*100+'%';d.style.top=(y-OY)/H*100+'%';for(const[n,f]of it){const b=document.createElement('button');b.textContent=n;b.onclick=()=>{closePop();f();};d.append(b);}cv.parentNode.append(d);pop=d;}
const menuPresets=()=>popup(397,126,PR.map((p,i)=>[(p[0]===name?'✓ ':'')+p[0],()=>preset(i)]));
addEventListener('pointerdown',e=>{if(pop&&!pop.contains(e.target)&&e.target!==cv)closePop();});

/* ---------- audio ---------- */
const $=i=>document.getElementById(i),say=s=>$('status').textContent=s;let ctx=null,node=null,src=null,playing=false,sp=0;
const sim=new ClipDSP(44100);sim.set(P);
function push(){sim.set(P);if(node)node.port?node.port.postMessage(P):node.dsp.set(P);}
function loop(sr){const q=60/124,n=Math.round(q*16*sr),L=new Float32Array(n),R=new Float32Array(n);let sd=9;const rnd=()=>(sd=sd*16807%2147483647)/1073741823.5-1,bass=[43.65,43.65,51.91,38.89],ch=[[174.6,207.7,261.6],[174.6,207.7,261.6],[207.7,261.6,311.1],[155.6,196,233.1]];
  for(let i=0;i<n;i++){const t=i/sr,k=t%q,s=(t+q)%(2*q),h=(t+q/2)%q,b=Math.floor(t/(q*4))%4,z=rnd(),o=(t+q/2)%q,f=bass[b]*2;let v=.8*Math.sin(TAU*(46*k+7.2*(1-Math.exp(-k*34))))*Math.exp(-k*8);v+=.34*z*Math.exp(-s*24)+.13*z*Math.exp(-h*60);
    v+=.2*(Math.sin(TAU*f*t)+.35*Math.sin(TAU*2*f*t))*Math.min(1,o*200)*Math.exp(-o*5);const c=(t+q*.25)%(q*1.5);let m=0;for(const u of ch[b])m+=Math.sin(TAU*u*2*t)+.4*Math.sin(TAU*u*4*t);m*=.035*Math.min(1,c*300)*Math.exp(-c*7);L[i]=v+m*1.2;R[i]=v*.97+m*.8+.02*rnd()*Math.exp(-h*60);}return[L,R];}
const WK=`class X extends AudioWorkletProcessor{constructor(){super();this.d=null;this.n=0;this.port.onmessage=e=>{if(!this.d)this.d=new ClipDSP(sampleRate);this.d.set(e.data);};}
process(i,o){const a=i[0],b=o[0],n=b[0].length,z=this.z||(this.z=new Float32Array(n));if(!this.d)return true;this.d.process([a[0]||z,a[1]||a[0]||z],[b[0],b[1]||new Float32Array(n)],n);if(++this.n%8===0)this.port.postMessage(this.d.take());return true;}}registerProcessor('clip',X);`;
async function init(){if(ctx)return;ctx=new(window.AudioContext||webkitAudioContext)();SR=ctx.sampleRate;
  try{const u=URL.createObjectURL(new Blob([$('dsp').textContent+'\n'+WK],{type:'text/javascript'}));await ctx.audioWorklet.addModule(u);node=new AudioWorkletNode(ctx,'clip',{outputChannelCount:[2]});node.port.onmessage=e=>feed(e.data);}
  catch(_){node=ctx.createScriptProcessor(1024,2,2);node.dsp=new ClipDSP(SR);node.dsp.set(P);node.onaudioprocess=e=>{const i=e.inputBuffer,o=e.outputBuffer;node.dsp.process([i.getChannelData(0),i.getChannelData(1)],[o.getChannelData(0),o.getChannelData(1)],1024);feed(node.dsp.take());};}
  node.connect(ctx.destination);push();}
function stop(){if(src){try{src.stop();}catch(_){}src.disconnect();src=null;}playing=false;$('play').textContent='▶ Escuchar loop';}
async function play(mk,txt){stop();await init();await ctx.resume();src=ctx.createBufferSource();src.buffer=mk();src.loop=true;src.connect(node);src.start();playing=true;$('play').textContent='■ Detener';say(txt);}
$('play').onclick=()=>{if(playing){stop();say('Sin sonido: la pantalla sigue analizando el loop.');return;}play(()=>{const[l,r]=loop(ctx.sampleRate),b=ctx.createBuffer(2,l.length,ctx.sampleRate);b.copyToChannel(l,0);b.copyToChannel(r,1);return b;},'Sonando: loop de prueba. Sube INPUT GAIN y compara con BYPASS.');};
$('file').onclick=()=>$('af').click();$('af').onchange=async e=>{const f=e.target.files[0];e.target.value='';if(!f)return;try{await init();const b=await ctx.decodeAudioData(await f.arrayBuffer());await play(()=>b,'Sonando: '+f.name);}catch(_){say('No pude leer ese archivo. Prueba con WAV o MP3.');}};
let Q={l:[0,0],g:[0,0],drive:0,rms:0,glue:0};
function feed(m){for(let c=0;c<2;c++){Q.l[c]=Math.max(Q.l[c],m.l[c]);Q.g[c]=Math.max(Q.g[c],m.g[c]);}Q.drive=Math.max(Q.drive,m.drive);Q.rms=m.rms;Q.glue=m.glue;for(const c of m.cols){wave[head]=c;head=(head+1)%N;}}
let last=0;const SL=loop(44100),O=[new Float32Array(4096),new Float32Array(4096)];
function frame(t){const dt=Math.min(.05,(t-last)/1000||.016);last=t;
  if(!playing){const n=Math.min(2205,Math.round(dt*44100)),a=new Float32Array(n),b=new Float32Array(n);for(let i=0;i<n;i++){a[i]=SL[0][sp];b[i]=SL[1][sp];sp=(sp+1)%SL[0].length;}sim.process([a,b],O,n);feed(sim.take());}
  let pk=-100,gr=0;for(let c=0;c<2;c++){const l=Q.l[c]>1e-5?20*Math.log10(Q.l[c]):-100,r=-toDb(1-Math.min(Q.g[c],.9999));M.l[c]=Math.max(l,M.l[c]-24*dt);M.r[c]=Math.max(r,M.r[c]-14*dt,0);pk=Math.max(pk,l);gr=Math.max(gr,r);}
  const d=Math.min(Q.drive,2);M.dot=d>M.dot?d:M.dot*Math.exp(-dt*6);if(pk>=M.pk){M.pk=pk;M.pt=1.5;}else if((M.pt-=dt)<=0)M.pk-=30*dt;if(gr>=M.gr){M.gr=gr;M.gt=3;}else if((M.gt-=dt)<=0)M.gr=Math.max(0,M.gr-10*dt);
  M.rms=Q.rms>1e-5?20*Math.log10(Q.rms):-100;M.hp=Math.max(M.hp,pk);M.hr=Math.max(M.hr,M.rms);M.hg=Math.max(M.hg,gr);glueDb=Q.glue>glueDb?Q.glue:Math.max(Q.glue,glueDb-dt*1.5);Q.l=[0,0];Q.g=[0,0];Q.drive=0;
  slide+=((P.clink?1:0)-slide)*Math.min(1,dt*18);paint();requestAnimationFrame(frame);}
const fit=()=>{const r=cv.getBoundingClientRect(),w=Math.round(Math.min(2496,r.width*Math.min(2,Math.max(1,devicePixelRatio||1))));if(w&&cv.width!==w){cv.width=w;cv.height=Math.round(w*H/W);}};
new ResizeObserver(fit).observe(cv);
(async()=>{for(const i of document.querySelectorAll('#art img')){await i.decode().catch(()=>{});IM[i.dataset.k]=i;}try{await document.fonts.load('400 16px RichPanel');await document.fonts.load('500 16px RichPanel');}catch(_){}fit();requestAnimationFrame(frame);})();
