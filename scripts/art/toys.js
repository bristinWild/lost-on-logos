// Toys: chunky solids with a thick outline, a lit top and shaded sides, as SVG.
// World: x and y on the ground, z up. No dependencies.
const rrect=(x0,y0,x1,y1,r,n)=>{r=Math.min(r,(x1-x0)/2,(y1-y0)/2);const o=[];[[x1-r,y1-r,0],[x0+r,y1-r,90],[x0+r,y0+r,180],[x1-r,y0+r,270]].forEach(([cx,cy,a])=>{for(let i=0;i<=n;i++){const t=(a+90*i/n)*Math.PI/180,nu=Math.cos(t),nv=Math.sin(t);o.push({u:cx+r*nu,v:cy+r*nv,nu,nv})}});return o};
const hull=p=>{p=p.slice().sort((a,b)=>a[0]-b[0]||a[1]-b[1]);const h=q=>{const o=[];for(const c of q){while(o.length>1){const a=o[o.length-2],b=o[o.length-1];if((b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])>0)break;o.pop()}o.push(c)}o.pop();return o};return h(p).concat(h(p.slice().reverse()))};
const run=(ring,keep)=>{const k=ring.map(keep),n=ring.length;let s=k.findIndex((v,i)=>v&&!k[(i+n-1)%n]);if(s<0)return ring;const o=[];for(let i=0;i<n&&k[(s+i)%n];i++)o.push(ring[(s+i)%n]);return o};
const ringAt=(P,ring,z)=>ring.map(q=>P(q.u,q.v,z));
const INK='#1d2560';
const hex=c=>[1,3,5].map(i=>parseInt(c.substr(i,2),16));
const mix=(a,b,t)=>'#'+hex(a).map((v,i)=>Math.round(v+(hex(b)[i]-v)*t).toString(16).padStart(2,'0')).join('');
const dark=(c,t=.3)=>mix(c,'#1d2560',t),light=(c,t=.3)=>mix(c,'#ffffff',t);
const f=n=>+n.toFixed(1);
const pts=a=>a.map(p=>f(p[0])+','+f(p[1])).join(' ');
const pg=(a,fill,extra='')=>`<polygon points="${pts(a)}" fill="${fill}" ${extra}/>`;
const ink=(w=3,c=INK)=>`stroke="${c}" stroke-width="${w}" stroke-linejoin="round" stroke-linecap="round"`;
function scene(S,az=45,k=.5){const a=az*Math.PI/180,c=Math.cos(a)*S,n=Math.sin(a)*S,h=Math.sqrt(1-k*k)*S;
 const P=(x,y,z)=>[x*c-y*n,(x*n+y*c)*k-z*h],front=q=>q.nu*n+q.nv*c>1e-6;
 const o={P,front,out:[]};
 o.box=(x0,y0,x1,y1,z0,z1,r,c,w=3,opt={})=>{const ring=rrect(x0,y0,x1,y1,r,6),b=Math.min(1.2,r*.5+.2);
  const sil=hull(ringAt(P,ring,z0).concat(ringAt(P,ring,z1)));let s=pg(sil,dark(c,.2));
  for(let i=0;i<ring.length;i++){const a=ring[i],q=ring[(i+1)%ring.length];if(!front(a)&&!front(q))continue;const t=Math.max(0,Math.min(1,.5+(a.nv-a.nu)/2*.9));
   const col=mix(dark(c,.36),dark(c,.12),t);s+=pg([P(a.u,a.v,z0),P(q.u,q.v,z0),P(q.u,q.v,z1),P(a.u,a.v,z1)],col,`stroke="${col}" stroke-width=".7"`)}
  s+=pg(ringAt(P,ring,z1),opt.top||c);
  if(!opt.flat){const inn=rrect(x0+b,y0+b,x1-b,y1-b,Math.max(.2,r-b),6);s+=`<polyline points="${pts(ringAt(P,run(inn,q=>!front(q)),z1))}" fill="none" stroke="${light(opt.top||c,.6)}" stroke-width="${w*.7}" stroke-linecap="round"/>`}
  s+=pg(sil,'none',ink(w));o.out.push(s);return o};
 o.poly=(a,fill,w=0)=>{o.out.push(pg(a.map(p=>P(...p)),fill,w?ink(w):''));return o};
 o.ball=(x,y,z,r,c,w=3)=>{const [a,b]=P(x,y,z);o.out.push(ball(a,b,r,c,w));return o};
 o.tree=(x,y,z,h,c='#3fbf6b',w=2.6)=>{const [a,b]=P(x,y,z);const r=h*.42;o.out.push(`<ellipse cx="${f(a)}" cy="${f(b)}" rx="${f(r*.8)}" ry="${f(r*.4)}" fill="${INK}" opacity=".18"/><rect x="${f(a-h*.07)}" y="${f(b-h*.4)}" width="${f(h*.14)}" height="${f(h*.4)}" rx="${f(h*.06)}" fill="#a8643c" ${ink(w)}/>`+ball(a,b-h*.68,r,c,w));return o};
 o.pine=(x,y,z,h,c='#1f9d6c',w=2.6)=>{const [a,b]=P(x,y,z);let s=`<rect x="${f(a-h*.07)}" y="${f(b-h*.2)}" width="${f(h*.14)}" height="${f(h*.2)}" fill="#a8643c" ${ink(w)}/>`;
  for(let i=0;i<2;i++){const y0=b-h*(.14+.36*i),R=h*(.34-.09*i),t=h*.5;const d=`M${f(a-R)} ${f(y0)}Q${f(a)} ${f(y0+R*.55)} ${f(a+R)} ${f(y0)}L${f(a+h*.03)} ${f(y0-t)}Q${f(a)} ${f(y0-t-h*.04)} ${f(a-h*.03)} ${f(y0-t)}Z`;
   s+=`<path d="${d}" fill="${c}" ${ink(w)}/><path d="M${f(a)} ${f(y0-t+h*.05)}L${f(a+R*.86)} ${f(y0)}Q${f(a+R*.4)} ${f(y0+R*.26)} ${f(a+R*.2)} ${f(y0+R*.22)}Z" fill="${dark(c,.25)}"/>`}
  o.out.push(s);return o};
 o.house=(x,y,z,wx,wy,h,c,roof,w=3)=>{const x1=x+wx,y1=y+wy,e=.9,rh=wy*.62;
  o.box(x,y,x1,y1,z,z+h,.5,c,w,{flat:1});
  // windows on the +y face and a door on the +x face
  const W=(a,b,c0,d)=>o.poly([[a,y1+.05,c0],[b,y1+.05,c0],[b,y1+.05,d],[a,y1+.05,d]],'#bdf0ff',w*.75);
  const n=Math.max(1,Math.floor(wx/5));for(let i=0;i<n;i++){const m=x+wx*(i+.5)/n;W(m-1.2,m+1.2,z+h*.42,z+h*.78)}
  o.poly([[x1+.05,y+wy*.35,z],[x1+.05,y+wy*.65,z],[x1+.05,y+wy*.65,z+h*.62],[x1+.05,y+wy*.35,z+h*.62]],'#8a4b32',w*.75);
  // gable roof, ridge along x
  const m=(y+y1)/2,t=z+h;o.poly([[x1,y,t],[x1,y1,t],[x1,m,t+rh]],dark(c,.3),w);
  o.poly([[x-e,y-e,t-e*.4],[x1+e,y-e,t-e*.4],[x1+e,m,t+rh+.4],[x-e,m,t+rh+.4]],dark(roof,.35),w);
  o.poly([[x-e,y1+e,t-e*.4],[x1+e,y1+e,t-e*.4],[x1+e,m,t+rh+.4],[x-e,m,t+rh+.4]],roof,w);
  o.poly([[x+.6,y1+e*.1,t+.7],[x1-.6,y1+e*.1,t+.7],[x1-.6,y1-e*.5,t+1.7],[x+.6,y1-e*.5,t+1.7]],light(roof,.3));return o};
 o.g=()=>o.out.join('');return o}
let gid=0;const defs=[];
function ball(a,b,r,c,w=3){const id='b'+c.slice(1);if(!defs.some(d=>d.includes(`"${id}"`)))defs.push(`<radialGradient id="${id}" cx=".36" cy=".3" r=".75"><stop offset="0" stop-color="${light(c,.45)}"/><stop offset=".45" stop-color="${c}"/><stop offset="1" stop-color="${dark(c,.32)}"/></radialGradient>`);
 return `<circle cx="${f(a)}" cy="${f(b)}" r="${f(r)}" fill="url(#${id})" ${ink(w)}/><ellipse cx="${f(a-r*.35)}" cy="${f(b-r*.45)}" rx="${f(r*.22)}" ry="${f(r*.13)}" fill="#fff" opacity=".8" transform="rotate(-35 ${f(a-r*.35)} ${f(b-r*.45)})"/>`}
const svg=(x,y,w,h,body)=>{const s=`<svg xmlns="http://www.w3.org/2000/svg" viewBox="${f(x)} ${f(y)} ${f(w)} ${f(h)}" width="${f(w)}" height="${f(h)}"><defs>${defs.filter(d=>body.includes('#'+d.match(/id="([^"]+)/)[1]+')')).join('')}</defs>${body}</svg>`;return s};
// Pip, the lost map pin. mood: lost | glad | walk. Origin between the feet, about 200 tall.
function pip(mood='lost',c='#ff5548'){if(!defs.some(d=>d.includes('"pip"')))defs.push(`<radialGradient id="pip" cx=".34" cy=".24" r=".85"><stop offset="0" stop-color="${light(c,.5)}"/><stop offset=".38" stop-color="${c}"/><stop offset="1" stop-color="${dark(c,.38)}"/></radialGradient>`);
 const W=5,l=(d,w,col)=>`<path d="${d}" fill="none" ${ink(w+2*W)}/><path d="${d}" fill="none" ${ink(w,col)}/>`;
 const boot=(x,y,s,r=0)=>`<g transform="translate(${x} ${y}) rotate(${r}) scale(${s} 1)"><path d="M-9 -20h16v8q16 0 17 12q0 4-5 4h-28z" fill="#ffc52e" ${ink(W)}/><path d="M-9 1h32" ${ink(3)} /></g>`;
 let s=`<ellipse cx="0" cy="4" rx="62" ry="11" fill="${INK}" opacity=".22"/>`;
 // backpack
 s+=`<rect x="-84" y="-118" width="58" height="68" rx="20" fill="#2f7bff" ${ink(W)}/><rect x="-80" y="-86" width="26" height="28" rx="9" fill="#6aa5ff" ${ink(4)}/>`;
 const legs={lost:[['M-16 -44L-19 -16',-20,0,-1,0],['M16 -44L19 -16',20,0,1,0]],glad:[['M-14 -46Q-32 -40 -36 -20',-38,-2,-1,14],['M14 -46Q32 -40 36 -20',38,-2,1,-14]],walk:[['M-10 -44Q-26 -34 -36 -20',-40,-6,1,24],['M12 -44Q24 -34 26 -16',26,0,1,0]]}[mood];
 legs.forEach(q=>s+=l(q[0],9,'#ffd9c4')+boot(q[1],q[2],q[3],q[4]*q[3]));
 if(mood==='glad')s+=l('M-60 -112Q-92 -128 -98 -166',10,'#ffd9c4')+l('M60 -112Q92 -128 98 -166',10,'#ffd9c4');
 if(mood==='walk')s+=l('M-56 -100Q-82 -92 -88 -68',10,'#ffd9c4');
 // body: a solid pin
 s+=`<path d="M0 -36C-15 -36 -24 -48 -36 -64C-58 -92 -72 -108 -72 -140A72 72 0 0 1 72 -140C72 -108 58 -92 36 -64C24 -48 15 -36 0 -36Z" fill="url(#pip)" ${ink(W+1)}/><path d="M-52 -166Q-42 -192 -16 -200" fill="none" stroke="#fff" stroke-width="9" stroke-linecap="round" opacity=".75"/>`;
 // face
 s+=`<circle cx="4" cy="-138" r="49" fill="${dark(c,.4)}"/><circle cx="5" cy="-136" r="47" fill="#fff6e6" ${ink(W-1)}/>`;
 const eye=(x,y,r,px,py)=>`<ellipse cx="${x}" cy="${y}" rx="${r}" ry="${r*1.18}" fill="#fff" ${ink(3.6)}/><circle cx="${x+px}" cy="${y+py}" r="${r*.52}" fill="${INK}"/><circle cx="${x+px-2.4}" cy="${y+py-3}" r="${r*.18}" fill="#fff"/>`;
 if(mood==='glad')s+=`<path d="M-26 -142q11 -17 22 0M14 -142q11 -17 22 0" fill="none" ${ink(6)}/><path d="M-16 -128Q5 -130 26 -128Q24 -100 5 -100Q-14 -100 -16 -128Z" fill="#8c1f3c" ${ink(4)}/><path d="M-7 -108Q5 -118 17 -108Q12 -102 5 -102Q-3 -102 -7 -108Z" fill="#ff8a8a"/>`;
 else if(mood==='walk')s+=eye(-8,-144,14,5,1)+eye(24,-144,14,5,1)+`<path d="M-4 -115Q10 -104 24 -116" fill="none" ${ink(5)}/>`;
 else s+=eye(-13,-144,15,-5,3)+eye(23,-146,17,6,-6)+`<path d="M-30 -170q12 -10 22 -4M14 -178q14 -4 22 6" fill="none" ${ink(5)}/><path d="M-8 -113q6 -8 12 0t12 0" fill="none" ${ink(5)}/>`;
 s+=`<ellipse cx="-29" cy="-122" rx="8" ry="5" fill="#ff9d8f" opacity=".8"/><ellipse cx="39" cy="-122" rx="8" ry="5" fill="#ff9d8f" opacity=".8"/>`;
 if(mood==='lost'){ // an open map, held the wrong way up
  s+=`<g transform="translate(6 -62) rotate(-7)"><path d="M-54 -22L-18 -30L18 -22L54 -30L54 22L18 30L-18 22L-54 30Z" fill="#eafff2" ${ink(W)}/><path d="M-54 -22L-18 -30L-18 22L-54 30ZM18 -22L54 -30L54 22L18 30Z" fill="#a9ecc6" ${ink(3)}/><path d="M-42 8Q-26 -12 -8 4T26 -6" fill="none" stroke="#ff5548" stroke-width="5" stroke-dasharray="8 7" stroke-linecap="round"/><path d="M32 -10l10 8m0 -9l-9 10" ${ink(5)}/></g><circle cx="-50" cy="-52" r="11" fill="#ffd9c4" ${ink(W)}/><circle cx="63" cy="-66" r="11" fill="#ffd9c4" ${ink(W)}/>`;
 }
 if(mood==='walk')s+=l('M54 -96Q80 -96 90 -116',10,'#ffd9c4');
 return s}
module.exports={scene,svg,pip,ball,pg,ink,INK,mix,dark,light,f,pts,defs};
