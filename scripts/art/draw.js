#!/usr/bin/env node
// Draws the game's pictures as SVG into build/art; scripts/art/render.py turns
// them into the PNGs in src/qml/art. Map tiles come from build/shapes.json
// (scripts/art/outlines.py): with photos a green island, without a line drawing.
const fs=require('fs'),path=require('path');const L=require('./toys');const {scene,svg,pip,INK,ink,pts,f,dark,light,pg}=L;
const root=path.join(__dirname,'..','..'),shapes=JSON.parse(fs.readFileSync(path.join(root,'build/shapes.json')));
fs.rmSync(path.join(root,'build/art'),{recursive:true,force:true});fs.mkdirSync(path.join(root,'build/art'),{recursive:true});
const save=(n,s)=>fs.writeFileSync(path.join(root,'build/art',n+'.svg'),s);
const SIZE=150;
function shape(name){
 const area=r=>Math.abs(r.reduce((s,p,i)=>{const q=r[(i+1)%r.length];return s+p[0]*q[1]-q[0]*p[1]},0)/2);
 let P=shapes[name].map(r=>{const o=[];for(let i=0;i<r.length;i+=2)o.push([r[i]/1000,r[i+1]/1000]);return o}).sort((a,b)=>area(b)-area(a));
 const A=area(P[0]);P=P.filter(r=>area(r)>A*.012);
 const lat=P.flat().map(p=>p[1]),k=Math.cos((Math.min(...lat)+Math.max(...lat))/2*Math.PI/180);
 P=P.map(r=>r.map(p=>[p[0]*k,-p[1]]));
 const X=P.flat().map(p=>p[0]),Y=P.flat().map(p=>p[1]),x0=Math.min(...X),x1=Math.max(...X),y0=Math.min(...Y),y1=Math.max(...Y);
 const s=Math.min(SIZE/(x1-x0),SIZE*1.05/(y1-y0));
 return P.map(r=>{r=r.map(p=>[(p[0]-(x0+x1)/2)*s,(p[1]-(y0+y1)/2)*s]);
  // drop fine detail, then round: a toy, not an atlas
  const step=SIZE*.035,o=[r[0]];for(const p of r)if(Math.hypot(p[0]-o[o.length-1][0],p[1]-o[o.length-1][1])>step)o.push(p);
  if(Math.hypot(o[0][0]-o[o.length-1][0],o[0][1]-o[o.length-1][1])<step)o.pop();
  let q=o;for(let i=0;i<2;i++){const n=[];q.forEach((p,j)=>{const t=q[(j+1)%q.length];n.push([p[0]*.75+t[0]*.25,p[1]*.75+t[1]*.25],[p[0]*.25+t[0]*.75,p[1]*.25+t[1]*.75])});q=n}return q}).filter(r=>r.length>10)}
const inside=(p,r)=>{let c=false;for(let i=0,j=r.length-1;i<r.length;j=i++)if((r[i][1]>p[1])!==(r[j][1]>p[1])&&p[0]<(r[j][0]-r[i][0])*(p[1]-r[i][1])/(r[j][1]-r[i][1])+r[i][0])c=!c;return c};
const edge=(p,r)=>Math.min(...r.map(q=>Math.hypot(q[0]-p[0],q[1]-p[1])));
function rnd(s){return()=>{s=(s*16807)%2147483647;return s/2147483647}}
function tile(name,mode,color,o={}){const R=o.rings||shape(name),S=scene(1,o.az??-14,.66),P=S.P,H=o.h||20;
 const at=(r,z)=>r.map(p=>{const q=P(p[0],p[1],0);return[q[0],q[1]-z]});let s='';
 if(mode==='photo'){R.forEach(r=>{s+=`<polygon points="${pts(at(r,-13))}" fill="${INK}" opacity=".16" ${ink(8)}/>`});
  R.forEach(r=>{for(let z=0;z<=H;z+=2)s+=pg(at(r,z),INK,ink(7))});
  R.forEach(r=>{for(let z=0;z<=H;z+=1.5)s+=pg(at(r,z),z<H*.62?'#b8733f':dark(color,.28),`stroke="${z<H*.62?'#b8733f':dark(color,.28)}" stroke-width="1"`)});
  R.forEach((r,i)=>{const t=at(r,H);s+=pg(t,color,`stroke="${light(color,.45)}" stroke-width="3" stroke-linejoin="round"`)});
  const g=rnd(name.length*977+name.charCodeAt(0)*31+7),r=R[0],put=[];const xs=r.map(p=>p[0]),ys=r.map(p=>p[1]);
  for(let i=0;i<4000&&put.length<(o.n||7);i++){const p=[Math.min(...xs)+g()*(Math.max(...xs)-Math.min(...xs)),Math.min(...ys)+g()*(Math.max(...ys)-Math.min(...ys))];
   if(inside(p,r)&&edge(p,r)>9&&put.every(q=>Math.hypot(q[0]-p[0],q[1]-p[1])>(o.gap||24)))put.push(p)}
  put.sort((a,b)=>P(...a,0)[1]-P(...b,0)[1]);const T=scene(1,o.az??-14,.66);const p0=T.P;
  put.forEach((p,i)=>{const [a,b]=p0(p[0],p[1],0);
   const sub=scene(1.05,45,.5);if(i%4===1&&!o.wild){sub.house(-6,-5,0,13,10,9,['#ffe3a8','#ffd0dc','#d7e8ff'][i%3],['#ff5548','#2f7bff','#8a56f0'][(i+name.length)%3],2.4)}else if((o.cold||i%3===0)){sub.pine(0,0,0,30,o.cold?'#1c8f79':'#22a869',2.4)}else sub.tree(0,0,0,25,i%2?'#37b863':'#59c94f',2.4);
   s+=`<g transform="translate(${f(a)} ${f(b-H)})">${sub.g()}</g>`});
 }else{ // drawn: a line on tracing blue
  R.forEach(r=>{const b=at(r,0),t=at(r,H*.5);for(let z=0;z<=H*.5;z+=2)s+=pg(at(r,z),'#dcebff',`stroke="#2f5fd0" stroke-width="4" stroke-linejoin="round"`)});
  R.forEach(r=>{for(let z=0;z<H*.5;z+=1.5)s+=pg(at(r,z),'#c3dbff')});
  const id='c'+name.replace(/\W/g,'');s+=`<clipPath id="${id}">${R.map(r=>`<polygon points="${pts(at(r,H*.5))}"/>`).join('')}</clipPath>`;
  R.forEach(r=>s+=pg(at(r,H*.5),'#f3f8ff',`stroke="#2f5fd0" stroke-width="2.4" stroke-linejoin="round"`));
  let l='';const g=rnd(name.length*37+name.charCodeAt(1));const q=(x,y)=>{const p=P(x,y,0);return f(p[0])+' '+f(p[1]-H*.5)};
  for(let i=-3;i<=3;i++){const a=i*24+g()*10;l+=`M${q(-110,a)}Q${q(-30,a+g()*26-13)} ${q(110,a+g()*30-15)}`;const b=i*27+g()*10;l+=`M${q(b,-110)}Q${q(b+g()*30-15,0)} ${q(b+g()*30-15,110)}`}
  s+=`<g clip-path="url(#${id})"><path d="${l}" fill="none" stroke="#7ea6f2" stroke-width="2"/></g>`}
 save('map-'+name,svg(-100,-100,200,195,s))}

const G='#6fd44f',Y='#ffcf3f',M='#4fd3a2',O='#ff9f45',C='#eaf6ff',tones=[M,G,Y,O];
const cold=['canada','finland','norway','sweden'],own={brazil:G,austria:G,chile:G,ireland:G,great_britain:G,czech_republic:O,belgium:Y,denmark:M,argentina:M,switzerland:Y,japan:O,spain:O,italy:G,us_california:Y,us_texas:O};
const more={chile:{n:5,gap:16},canada:{cold:1,n:9}};
const withPhotos=fs.readdirSync(path.join(root,'src/photos')).map(n=>n.replace('.json',''));let i=0;
for(const n of Object.keys(shapes))tile(n,withPhotos.includes(n)?'photo':'line',cold.includes(n)?C:own[n]||tones[i++%4],{cold:cold.includes(n),...more[n]});
// a map of your own
tile('file','photo',M,{rings:[Array.from({length:60},(_,i)=>{const a=i*6*Math.PI/180,r=64+6*Math.sin(a*3)+4*Math.cos(a*5);return[r*Math.cos(a),r*Math.sin(a)]})]});
// hero: a town on a floating block
{const s=scene(5,45,.5);const P=s.P;
 s.box(-34,-34,34,34,-16,-5,9,'#b8733f',5,{flat:1});s.box(-35,-35,35,35,-6,0,9,'#6fd44f',5);
 const flat=(a,c,w=0)=>s.poly(a,c,w);
 flat([[-7,-34.5,0],[5,-34.5,0],[5,34.5,0],[-7,34.5,0]],'#5b6392',4);flat([[-34.5,4,0],[34.5,4,0],[34.5,15,0],[-34.5,15,0]],'#5b6392',4);flat([[-6.6,4,0],[4.6,4,0],[4.6,15,0],[-6.6,15,0]],'#5b6392');
 for(const y of[-31,-23,-15,-7,19,27])flat([[-1.6,y,0],[-.4,y,0],[-.4,y+4.5,0],[-1.6,y+4.5,0]],'#ffe27a');
 for(const x of[-31,-23,-15,9,17,25])flat([[x,9,0],[x+4.5,9,0],[x+4.5,10.2,0],[x,10.2,0]],'#ffe27a');
 s.pine(-28,-29,0,62).house(-26,-22,0,15,12,14,'#ffd0dc','#8a56f0',4).tree(-13,-28,0,46);
 s.house(11,-29,0,18,13,17,'#d7e8ff','#ff5548',4).tree(31,-27,0,44,'#59c94f');
 s.tree(-30,-4,0,50,'#59c94f').tree(-14,-4,0,38);s.house(12,-9,0,13,10,10,'#ffe3a8','#2f7bff',4).tree(30,-1,0,50);
 s.tree(-28,21,0,44).pine(-18,28,0,50).tree(11,25,0,36,'#59c94f').pine(18,31,0,40);
 // the signpost nobody can agree on
 const [sx,sy]=P(24,20,0);const sg=(y,d,c,r)=>`<g transform="translate(${f(sx)} ${f(sy-y)}) rotate(${r}) scale(${d} 1)"><path d="M-14 -13H44L60 0L44 13H-14Z" fill="${c}" ${ink(4)}/><path d="M-6 -4H34M-6 4H20" stroke="#fff" stroke-width="4" stroke-linecap="round" opacity=".9"/></g>`;
 s.out.push(`<rect x="${f(sx-5)}" y="${f(sy-128)}" width="10" height="128" rx="4" fill="#c98a52" ${ink(4)}/>`+sg(108,1,'#2f7bff',-5)+sg(78,-1,'#ff9f45',-4)+sg(50,1,'#22a869',6));
 const [px,py]=P(-9,17,0);s.out.push(`<g transform="translate(${f(px)} ${f(py+8)}) scale(.98)">${pip('lost')}</g>`);
 save('hero',svg(-275,-250,550,530,s.g()))}
for(const m of['lost','glad','walk'])save('pip-'+m,svg(-120,-222,240,240,pip(m)));
