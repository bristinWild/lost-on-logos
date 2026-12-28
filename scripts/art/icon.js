#!/usr/bin/env node
// The app's icon: Pip's face on a small green island. SVG to stdout, or with a
// name (lost, wink) that variant.
const L=require('./toys');const {scene,INK,ink,dark,light,defs}=L;
const kind=process.argv[2]||'lost',W=13;
const stop=(o,c)=>`<stop offset="${o}" stop-color="${c}"/>`;
let s=`<defs><linearGradient id="sky" x2="0" y2="1">${stop(0,'#4bbcf0')}${stop(1,'#b6ecff')}</linearGradient>
<radialGradient id="pin" cx=".34" cy=".22" r=".85">${stop(0,'#ffa79f')}${stop(.36,'#ff5548')}${stop(1,'#a83654')}</radialGradient>
<clipPath id="tile"><rect x="13" y="13" width="486" height="486" rx="112"/></clipPath></defs>`;
s+=`<rect x="13" y="13" width="486" height="486" rx="112" fill="url(#sky)"/><g clip-path="url(#tile)">`;
{const cloud=(x,y,k)=>`<path transform="translate(${x} ${y}) scale(${k})" d="M-70 24a24 24 0 0 1 6 -47a36 36 0 0 1 66 -14a28 28 0 0 1 46 16a23 23 0 0 1 12 45z" fill="#fff" ${ink(9/k)}/>`;s+=cloud(74,128,.62)+cloud(446,176,.6)}
// the island: a hill with its earth showing, coming out of the bottom
s+=`<path d="M-30 452Q256 344 542 452V560H-30Z" fill="#b8733f" ${ink(W)}/><path d="M-30 446Q256 326 542 446V484Q256 418 -30 484Z" fill="#6fd44f" ${ink(W)}/>`;
// a tree and a house, small enough to leave Pip alone
{const t=scene(6.2,45,.5);t.house(-5,-4,0,11,9,9,'#ffe3a8','#8a56f0',9);s+=`<g transform="translate(424 424)">${t.g()}</g>`;
 const u=scene(1);u.tree(0,0,0,128,'#37b863',10);s+=`<g transform="translate(82 436)">${u.g()}</g>`}
s+=`<g transform="translate(256 424) scale(1.05) translate(-256 -424)"><ellipse cx="256" cy="424" rx="74" ry="17" fill="${INK}" opacity=".25"/>`;
s+=`<path d="M256 424C238 424 226 404 208 380C160 318 112 284 112 200A144 144 0 0 1 400 200C400 284 352 318 304 380C286 404 274 424 256 424Z" fill="url(#pin)" ${ink(W+3)}/>`;
s+=`<path d="M148 172Q164 108 220 86" fill="none" stroke="#fff" stroke-width="18" stroke-linecap="round" opacity=".85"/>`;
s+=`<circle cx="262" cy="206" r="101" fill="${dark('#ff5548',.42)}"/><circle cx="263" cy="209" r="97" fill="#fff6e6" ${ink(W-2)}/>`;
const eye=(x,y,r,px,py)=>`<ellipse cx="${x}" cy="${y}" rx="${r}" ry="${r*1.18}" fill="#fff" ${ink(10)}/><circle cx="${x+px}" cy="${y+py}" r="${r*.55}" fill="${INK}"/><circle cx="${x+px-5}" cy="${y+py-6}" r="${r*.2}" fill="#fff"/>`;
if(kind==='wink')s+=eye(224,196,33,6,2)+`<path d="M276 200q24 -26 48 0" fill="none" ${ink(14)}/><path d="M228 246Q264 250 300 244Q296 290 264 290Q232 290 228 246Z" fill="#8c1f3c" ${ink(9)}/><path d="M246 278q18 -16 36 0q-18 14 -36 0z" fill="#ff8a8a"/>`;
else s+=eye(223,196,32,-10,7)+eye(301,192,36,12,-12)+`<path d="M236 262q13 -17 26 0t26 0" fill="none" ${ink(12)}/>`;
s+=`<ellipse cx="190" cy="243" rx="15" ry="10" fill="#ff9d8f"/><ellipse cx="336" cy="243" rx="15" ry="10" fill="#ff9d8f"/></g></g>`;
s+=`<rect x="13" y="13" width="486" height="486" rx="112" fill="none" ${ink(17)}/>`;
process.stdout.write(`<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 512 512" width="512" height="512"><defs>${defs.join('')}</defs>${s}</svg>`);
