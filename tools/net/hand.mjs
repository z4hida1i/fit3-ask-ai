// strokes the way a finger on the band gives them
export const mk=seed=>{let s=seed;const r=()=>{s=(s+0x6D2B79F5)|0;let t=Math.imul(s^(s>>>15),1|s);t=(t+Math.imul(t^(t>>>7),61|t))^t;return((t^(t>>>14))>>>0)/4294967296};r.n=()=>(r()+r()+r()+r()-2)*1.0;return r};      // n: sd ~.58
const ext=l=>{let a=1e9,b=-1e9,c=1e9,d=-1e9;for(const[x,y]of l){a=Math.min(a,x);b=Math.max(b,x);c=Math.min(c,y);d=Math.max(d,y)}return[a,c,b,d]};
export function norm(st){const e=ext(st.flat()),z=Math.max(e[2]-e[0],e[3]-e[1])||1;return st.map(l=>l.map(p=>[(p[0]-e[0])/z,(p[1]-e[1])/z]))}
const big=l=>{const e=ext(l);return e[2]-e[0]+e[3]-e[1]};
// o: amount of distortion 0..1; returns integer strokes in pixels, origin near 0
export function finger(st0,r,o,join=.25){
  let st=norm(st0).filter((l,i,a)=>a.length===1||big(l)>.13||(r()<.1&&big(l)>.04)); if(!st.length)st=norm(st0).slice(0,1);
  if(o&&st.length>1&&r()<.12)st=[...st].sort(()=>r()-.5); if(o)st=st.map(l=>r()<.08?[...l].reverse():l);
  if(st.length>1&&r()<join){const out=[st[0]];for(const l of st.slice(1)){const a=out[out.length-1],e=a[a.length-1],d=p=>Math.hypot(p[0]-e[0],p[1]-e[1]),q=r()<.25&&d(l[l.length-1])<d(l[0])?[...l].reverse():l;out[out.length-1]=a.concat(q)}st=out}      // without lifting
  const size=95+r()*60,rot=r.n()*.16*o,sl=r.n()*.28*o,ax=Math.exp(r.n()*.26*o),ay=Math.exp(r.n()*.12*o),c=Math.cos(rot),s=Math.sin(rot),w=[0,1,2,3].map(()=>[r.n()*.07*o,r()*6.3,1.5+r()*4]);
  const step=3+r()*r()*26,round=r()<.5?step*(.3+r()*.8):0;
  return st.map(l=>{let q=l.map(([x,y])=>{let X=x+sl*(.5-y),Y=y;X+=w[0][0]*Math.sin(w[0][1]+w[0][2]*Y)+w[1][0]*Math.sin(w[1][1]+w[1][2]*X);Y+=w[2][0]*Math.sin(w[2][1]+w[2][2]*X)+w[3][0]*Math.sin(w[3][1]+w[3][2]*Y);X*=ax;Y*=ay;return[(X*c-Y*s)*size,(X*s+Y*c)*size]});
    const d=[];for(let i=1;i<q.length;i++){const n=Math.max(1,Math.round(Math.hypot(q[i][0]-q[i-1][0],q[i][1]-q[i-1][1])/2));for(let j=0;j<n;j++)d.push([q[i-1][0]+(q[i][0]-q[i-1][0])*j/n,q[i-1][1]+(q[i][1]-q[i-1][1])*j/n])}d.push(q[q.length-1]);
    const R=Math.round(round/2),k=Math.max(1,Math.round(step/2)),out=[];const at=i=>{let x=0,y=0,n=0;for(let j=Math.max(0,i-R);j<=Math.min(d.length-1,i+R);j++){x+=d[j][0];y+=d[j][1];n++}return[Math.round(x/n+r.n()*1.2*o),Math.round(y/n+r.n()*1.2*o)]};
    for(let i=0;i<d.length;i+=k)out.push(at(i));if(d.length>1)out.push(at(d.length-1));return out.filter((p,i)=>!i||p[0]!==out[i-1][0]||p[1]!==out[i-1][1])}).slice(0,4)}
export function feed(X,st){X.clear();st.forEach((l,i)=>{const n=Math.min(40,l.length);for(let j=0;j<n;j++){const p=l[n>1?Math.floor(j*(l.length-1)/(n-1)):0];X.pt(i,p[0],p[1])}});return st.length}
export const cls=c=>/\d/.test(c)?26+ +c:c.toLowerCase().charCodeAt(0)-97;
