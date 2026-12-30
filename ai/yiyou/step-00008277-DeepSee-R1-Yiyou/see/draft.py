"""BP 与普通对战共用官方携带规则。数量是整名单共享配额，不能按精灵逐只计。"""
from pathlib import Path
from paths import ENGINE
import json
import numpy as np

FILE=ENGINE/"scripts/data/raw/unity_json/pvpBan.json"
FREE=-1
LADDER,PLAIN=1,2

class Rules:
    def __init__(self,ids):
        self.ids=np.asarray(ids)
        data=json.loads(FILE.read_text())["data"]
        self.groups={m:(g,r["quantity"]) for g,r in enumerate(data) for m in r["name"]}
        self.cap=np.array([r["quantity"] for r in data]+[len(ids)])
        self.labels=np.array([self.groups[i][0] if i in self.groups else len(data) for i in ids],np.int32)
        self.membership=np.array([r["quantity"] for r in data]+[FREE],np.int32)
        self.other=np.array([(m,q) for m,(_,q) in self.groups.items() if m not in ids],np.int32).reshape(-1,2)

    def styles(self,rng,n,mix):
        """每局两边的背包风格：随机、天梯常用、不带限制精灵。hard 是一边天梯阵、另一边随机，hard 里 plain 比例的随机边一只限制精灵都不带。"""
        style=np.zeros((n,2),np.int32)
        u=rng.random(n)
        hard=u<mix["hard"]
        style[(u>=mix["hard"])&(u<mix["hard"]+mix["ladder"])]=LADDER
        seat=rng.integers(2,size=n)
        style[hard,seat[hard]]=LADDER
        plain=hard&(rng.random(n)<mix["plain"])
        style[plain,1-seat[plain]]=PLAIN
        return style

    def draw(self,rng,n,size,shuffle,style=None,ladder=None):
        if not 6<=size<=12:
            raise ValueError("携带数量须为 6 至 12")
        labels=np.tile(self.labels,(n,1))
        change=rng.random(n)<shuffle
        labels[change]=self.labels[rng.random((change.sum(),len(self.ids))).argsort(1)]
        # 两方共用同一份本局名单。按随机顺序取各池配额内的前若干只。
        key=rng.random((n,2,len(self.ids)))
        if style is not None:
            # 按天梯出场加被禁次数加权，不放回地排次序。
            key=np.where((style==LADDER)[:,:,None],-np.log1p(-key)/ladder,key)
            limited=self.membership[labels]!=FREE
            key[(style==PLAIN)[:,:,None]&limited[:,None,:]]=np.inf
        order=key.argsort(2)
        groups=np.take_along_axis(labels[:,None,:],order,axis=2)
        legal=np.ones_like(order,dtype=bool)
        for g,limit in enumerate(self.cap):
            same=groups==g
            legal&=~same|(same.cumsum(2)<=limit)
        if style is not None:
            legal&=np.isfinite(np.take_along_axis(key,order,axis=2))
        if (legal.sum(2)<size).any():
            raise ValueError("当前可用池不足以组成合法队伍")
        keep=np.argsort(~legal,axis=2,kind="stable")[:,:,:size]
        return np.take_along_axis(order,keep,axis=2),self.membership[labels]

    def public(self,levels):
        n=len(levels)
        pairs=np.empty((n,len(self.ids)+len(self.other),2),np.float32)
        pairs[:,:len(self.ids),0]=self.ids
        pairs[:,:len(self.ids),1]=levels
        pairs[:,len(self.ids):]=self.other
        pairs/=np.array([5000,12],np.float32)
        return pairs.reshape(n,-1)

class Draft:
    def __init__(self,pool,teams,levels):
        self.pool=pool
        self.teams=teams
        self.levels=levels
        self.public=pool.rules.public(levels)
        self.n=len(teams)
        self.turn=0
        self.banned=np.zeros_like(teams,dtype=bool)
        self.chosen=np.zeros_like(teams,dtype=np.int32)
        self.order=np.empty((self.n,2,6),np.int32)
        from env import A,D
        cols=D+self.public.shape[1]
        key=(self.n,cols)
        buf=getattr(pool,'_bp_buf',None)
        if buf is None or buf[0]!=key:
            px=pm=None
            nx=np.zeros((self.n,2,cols),np.float32)
            nm=np.zeros((self.n,2,A),bool)
            nx[:,:,D-1]=1
            pool._bp_buf=(key,px,pm,nx,nm)
        _,self._pinned_x,self._pinned_m,self._x,self._mask=pool._bp_buf
        self._x[:,:,D:]=self.public[:,None,:]

    def view(self):
        x=self._x
        mask=self._mask
        x[:,:,:160]=0
        mask.fill(False)
        # 候选序号 0..11，禁用阶段为对方，选择阶段为己方。
        for s in range(2):
            target=1-s if self.turn<3 else s
            x[:,s,0]=self.turn/9
            x[:,s,1]=self.turn<3
            x[:,s,2]=self.turn==3
            mask[:,s,:12]=~self.banned[:,target]&~self.chosen[:,target].astype(bool)
            for row,p in enumerate((target,1-target)):
                members=self.teams[:,p]
                start=16+row*12*6
                z=x[:,s,start:start+12*6].reshape(self.n,12,6)
                z[:,:,0]=self.pool.ids[members]/5000
                z[:,:,1]=np.take_along_axis(self.levels,members,1)/12
                # 仅在阶段结束后公开对手在本阶段的决定。
                if self.turn>=3 or p!=s:
                    z[:,:,2]=self.banned[:,p]
                if p==s:
                    z[:,:,3]=self.chosen[:,p]/6
                elif self.turn>3:
                    z[:,:,3]=(self.chosen[:,p]==1)/6
                z[:,:,4:6]=self.pool.attributes[members]
        return x,mask

    def commit(self,actions):
        if self.turn>=9 or actions.shape!=(self.n,2):
            raise ValueError("BP 阶段或动作形状错误")
        batch=np.arange(self.n)[:,None]
        sides=np.array([1,0]) if self.turn<3 else np.array([0,1])
        k=batch,sides,actions
        if ((actions<0)|(actions>=12)).any() or self.banned[k].any() or self.chosen[k].any():
            raise ValueError("不可重复禁选或选择被禁精灵")
        if self.turn<3:
            self.banned[k]=True
        else:
            self.chosen[k]=self.turn-2
            self.order[:,:,self.turn-3]=self.teams[k]
        self.turn+=1

    def attach(self,plan):
        """只接续双方已禁名单和对面原始候选，决不携带选中的后五只或其顺序。"""
        if self.turn!=9 or plan.shape!=(self.n,2,105+len(self.pool.ids)):
            raise ValueError('须完成九步禁选')
        ids=self.pool.ids[self.teams]
        bans=ids[self.banned].reshape(self.n,2,3)
        public=np.concatenate((np.ones((self.n,2,1),np.int32),bans,bans[:,::-1],ids[:,::-1]),2)
        return np.concatenate((plan,public.astype(np.int32)),2)
