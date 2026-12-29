# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Pete Walton
# Wins a game of FreeCell, and says where the pen goes to do it: solve.py NUMBER
import heapq,sys
def deal(seed):
    order=[2,3,1,0]; pack=[order[i%4]*13+i//4+1 for i in range(52)]; cols=[[] for _ in range(8)]; left=52
    for i in range(52):
        seed=(seed*214013+2531011)&0x7fffffff; j=(seed>>16)%left; left-=1; cols[i%8].append(pack[j]); pack[j]=pack[left]
    return cols
su=lambda c:(c-1)//13
rk=lambda c:(c-1)%13+1
red=lambda c:su(c)&1
def tidy(h,ce,co):
    h=list(h);ce=list(ce);co=[list(x) for x in co]
    any_=True
    while any_:
        any_=False
        for p in range(4,16):
            pile=[ce[p-4]] if p<8 and ce[p-4] else co[p-8] if p>=8 else []
            if not pile: continue
            c=pile[-1];k=rk(c);s=su(c)
            if (k<=2 or (h[(s+1)%4]>=k-1 and h[(s+3)%4]>=k-1)) and h[s]==k-1:
                h[s]+=1; any_=True
                if p<8: ce[p-4]=0
                else: co[p-8].pop()
    return tuple(h),tuple(ce),tuple(tuple(x) for x in co)
def moves(st):
    h,ce,co=st; free=ce.count(0); empty=sum(1 for c in co if not c)
    for p in range(4,16):
        pile=([ce[p-4]] if ce[p-4] else []) if p<8 else co[p-8]
        if not pile: continue
        c=pile[-1]
        if h[su(c)]==rk(c)-1: yield (p,len(pile),su(c))
        i=len(pile)
        while True:
            c=pile[i-1]; n=len(pile)-i+1; seen=False
            for t in range(8):
                if t+8==p: continue
                q=co[t]
                if q:
                    if red(c)==red(q[-1]) or rk(c)!=rk(q[-1])-1: continue
                    room=(free+1)*2**empty
                else:
                    if seen or (p>=8 and i==1): continue
                    seen=True; room=(free+1)*2**(empty-1)
                if n<=room: yield (p,i,t+8)
            if p<8 or i==1 or red(pile[i-2])==red(c) or rk(pile[i-2])!=rk(c)+1: break
            i-=1
        if p>=8 and free: yield (p,len(pile),4+ce.index(0))
def do(st,m):
    h,ce,co=st;h=list(h);ce=list(ce);co=[list(x) for x in co];p,i,t=m
    if p<8: r=[ce[p-4]];ce[p-4]=0
    else: r=co[p-8][i-1:]; del co[p-8][i-1:]
    if t<4: h[t]+=1
    elif t<8: ce[t-4]=r[0]
    else: co[t-8]+=r
    return tidy(h,ce,co)
def score(st):
    h,ce,co=st; v=(52-sum(h))*2+sum(1 for c in ce if c)*2
    for col in co:
        for a,b in zip(col,col[1:]):
            if rk(b)>=rk(a): v+=1
            if red(a)==red(b) or rk(a)!=rk(b)+1: v+=1
        lo=99
        for c in col:
            if rk(c)>lo: v+=1
            lo=min(lo,rk(c))
    return v
def solve(n):
    st=tuple([0]*4),tuple([0]*4),tuple(map(tuple,deal(n)))
    q=[(score(st),0,st)];k=0;par={st:None}
    while q:
        _,_,s=heapq.heappop(q)
        if sum(s[0])==52:
            out=[]
            while par[s]: m,s=par[s]; out.append((s,m))
            return out[::-1]
        for m in moves(s):
            t=do(s,m)
            if t not in par: par[t]=(m,s);k+=1;heapq.heappush(q,(score(t),k,t))
def cardy(col,i):
    u=18;n=len(col)
    if n>1:u=min(u,(232-70)//(n-1))
    return 4+(i-1)*u
a=solve(int(sys.argv[1])); cmd=[]
for (h,ce,co),(p,i,t) in a:
    x,y=(4,4+(p-4)*59) if p<8 else (63+(p-8)*57,cardy(co[p-8],i))
    if t<4:x2,y2=584,4+t*59
    elif t<8:x2,y2=4,4+(t-4)*59
    else: x2,y2=63+(t-8)*57,cardy(co[t-8],len(co[t-8])) if co[t-8] else 4
    cmd.append(f"drag {x+20} {y+5} {x2+20} {y2+5}")
print(len(a),file=sys.stderr)
print(" ".join(cmd))
