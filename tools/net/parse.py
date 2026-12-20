import sys,json,re
D={}; it=iter(open(sys.argv[1],encoding='latin1')); cur=None
for l in it:
    if l.startswith('WORD'):
        _,ch,sid=l.split()[:3]; w,rep=sid.rsplit('-',1); cur=D.setdefault(w,{}).setdefault(ch,[]); cur.append([])
    elif l.strip().startswith('POINTS'):
        v=list(map(int,l.split('#')[1].split())); cur[-1].append([[v[i],v[i+1]] for i in range(0,len(v),2)])
O={}
for w in D:
    O[w]={c:D[w][c] for c in D[w] if re.fullmatch('[a-zA-Z0-9]',c)}
json.dump(O,open(sys.argv[2],'w'),separators=(',',':')); print(len(O),'writers',sum(len(x) for w in O.values() for x in w.values()),'samples', sum('tst' in w for w in O),'test writers')
