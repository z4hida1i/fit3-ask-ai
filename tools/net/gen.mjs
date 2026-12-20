// gen.mjs uji.json out.bin which(trn|tst|all) copies rejectShare seed distort
import fs from 'fs'; import{mk,finger,feed,cls}from'./hand.mjs';
const[,,J,OUT,SET,K,REJ,SEED,DI]=process.argv,X=(await WebAssembly.instantiate(fs.readFileSync(new URL('./feat.wasm',import.meta.url)),{})).instance.exports,H=JSON.parse(fs.readFileSync(J)),r=mk(+SEED),FN=X.size(),o=+DI;
const items=[];let W=0;for(const w in H){if(SET!=='all'&&!w.startsWith(SET))continue;W++;for(const c in H[w])H[w][c].forEach(st=>items.push([c,st,w]))}
const rows=[];const add=(st,y,m)=>{const n=feed(X,st),p=X.feat(n);rows.push([Buffer.from(new Uint8Array(X.memory.buffer,p,FN)),y,m])};
for(let k=0;k<+K;k++)for(const[c,st]of items)add(finger(st,r,o),cls(c),/\d/.test(c)?1:0);
const N=Math.round(items.length*K*REJ);const L=items.filter(i=>!/\d/.test(i[0])),D=items.filter(i=>/\d/.test(i[0]));
for(let i=0,t=0;i<N&&t<N*9;t++){const dg=r()<.12?1:0,P=dg?D:L,a=P[Math.floor(r()*P.length)];if(r()<.6){const b=P[Math.floor(r()*P.length)],p=finger(a[1],r,o),q=finger(b[1],r,o);if(p.length+q.length>4)continue;const dx=Math.round(r.n()*22),dy=Math.round(r.n()*18);let u=p.concat(q.map(l=>l.map(v=>[v[0]+dx,v[1]+dy])));if(r()<.25)u=u.slice(0,-1).length>1?u.slice(r()<.5?1:0,r()<.5?undefined:-1):u;if(u.length<2)continue;add(u,36,dg)}else{const p=finger(a[1],r,o,0);if(p.length<2)continue;const z=r()<.5?p.slice(0,p.length-1):p.slice(1);add(z,36,dg)}i++}
for(let i=rows.length-1;i>0;i--){const j=Math.floor(r()*(i+1));[rows[i],rows[j]]=[rows[j],rows[i]]}
fs.writeFileSync(OUT,Buffer.concat(rows.map(x=>Buffer.concat([x[0],Buffer.from([x[1],x[2]])]))));console.log(OUT.split('/').pop(),W,'writers',rows.length,'rows of',FN+2);
