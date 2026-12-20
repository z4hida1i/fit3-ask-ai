import sys,os,numpy as np,torch,torch.nn as nn,json
torch.set_num_threads(int(os.environ.get('T','2'))); a=dict(x.split('=') for x in sys.argv[1:]); H=int(a.get('h',24)); ep=int(a.get('ep',10)); sel=a.get('sel','all'); wd=float(a.get('wd',1e-4)); drop=float(a.get('drop',0)); torch.manual_seed(1)
def load(fs):
    d=np.concatenate([np.fromfile(f,np.uint8).reshape(-1,FN+2) for f in fs]); return torch.tensor(d[:,:FN],dtype=torch.float32)/128, torch.tensor(d[:,FN].astype(np.int64)), torch.tensor(d[:,FN+1].astype(np.int64))
FN=int(a.get('fn',212)); G=(FN-12)//8
keep=np.array([i for i in range(FN) if i>=G*8 or sel=='all' or (sel=='dir' and i%8<4) or (sel=='ori' and i%8>=4)])
X,Y,M=load(a.get('trn','trn1.bin,trn2.bin').split(',')); X=X[:,keep]; mask=torch.zeros(2,37); mask[0,26:36]=-1e4; mask[1,:26]=-1e4
mu=X.mean(0)
tests={t:load([t]) for t in a.get('tst','tst0.bin,tst1.bin').split(',')}
net=nn.Sequential(nn.Linear(len(keep),H),nn.ReLU(),nn.Dropout(drop),nn.Linear(H,37)); opt=torch.optim.AdamW(net.parameters(),lr=4e-3,weight_decay=wd); B=int(a.get("b",512)); n=len(X); sch=torch.optim.lr_scheduler.OneCycleLR(opt,8e-3,total_steps=ep*(n//B+1))
W4=int(a.get('w4',0))
def q4(p):
    s=p.detach().abs().amax(1,keepdim=True).clamp(min=1e-6)/7.5; s=s*float(a.get('clip',.75)); return s,((p/s).round().clamp(-8,7)*s-p).detach()+p
def q8(p,per):      # fake quantisation, trained through
    s=p.detach().abs().amax()/127; return p+((p/s).round().clamp(-127,127)*s-p).detach()
def fwd(x,q): 
    if not q: return net(x)
    if W4:
        s,w=q4(net[0].weight); h=torch.relu(nn.functional.linear(x,w,net[0].bias)); V=net[3].weight*s[:,0]
        if W4==2: t=V.detach().abs().amax(1,keepdim=True)/7.5*.8; V=((V/t).round().clamp(-8,7)*t-V).detach()+V
        else: V=q8(V,0)
        return nn.functional.linear(h/s[:,0],V,net[3].bias)
    return nn.functional.linear(torch.relu(nn.functional.linear(x,q8(net[0].weight,0),net[0].bias)),q8(net[3].weight,0),net[3].bias)
KD=a.get('kd'); 
if KD: SL=torch.load(KD)
for e in range(ep):
    net.train(); p=torch.randperm(n)
    for i in range(0,n,B):
        j=p[i:i+B]; o=fwd(X[j],e>=ep//3)+mask[M[j]]; l=nn.functional.cross_entropy(o,Y[j])
        if KD: l=.3*l+.7*4*nn.functional.kl_div(nn.functional.log_softmax(o/2,1),torch.softmax(SL[j].float()/2+mask[M[j]],1),reduction='batchmean')
        opt.zero_grad(); l.backward(); nn.utils.clip_grad_value_(net.parameters(),1); opt.step(); sch.step()
net.eval(); out=[]
with torch.no_grad():
    for t,(x,y,m) in tests.items():
        g=fwd(x[:,keep],True)+mask[m]; L=(y<26); D=(y>=26)&(y<36); R=y==36; g2=g.clone(); g2[:,36]=-1e4; k=g2.topk(3,1)[1]; pr=g2.argmax(1)
        s='%s let %.1f top3 %.1f dig %.1f'%(t[:4],100*(pr==y)[L].float().mean(),100*(k==y[:,None]).any(1)[L].float().mean(),100*(pr==y)[D].float().mean())
        if R.any(): s+=' | glued seen %.0f, letters refused %.0f'%(100*(g.argmax(1)==36)[R].float().mean(),100*(g.argmax(1)==36)[~R].float().mean())
        out.append(s)
        if t==list(tests)[0]:
            w={}
            for yy,pp in zip(y[L].tolist(),pr[L].tolist()): w.setdefault(chr(97+yy),[]).append(yy==pp)
            worst=' '.join('%s%.0f'%(c,100*np.mean(v)) for c,v in sorted(w.items(),key=lambda v:np.mean(v[1]))[:10])
print('h=%d sel=%s fn=%d bytes=%d loss %.3f ; '%(H,sel,len(keep),(len(keep)*H//2 if W4 else len(keep)*H)+(H*37//2 if W4==2 else H*37)+4*(H+37),l.item())+' ; '.join(out)+' ; worst '+worst,flush=True)
if 'soft' in a:
    with torch.no_grad(): torch.save(torch.cat([net(X[i:i+4096]) for i in range(0,n,4096)]).half(),a['soft'])
if 'save' in a: torch.save((net.state_dict(),keep),a['save'])
