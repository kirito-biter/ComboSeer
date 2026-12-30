"""运行时 cwd 必须是私有 play/，让引擎按原路径加载数据库和插件。"""
import ctypes as ct
import json
import os
import sys
from pathlib import Path
import numpy as np
from draft import Rules

HERE=Path(__file__).resolve().parent
from schema21 import D,BOARD,MOVED,UNKNOWN_PET,moves,sources,tables
A=18

def probs(weights):
    w=np.array(list(weights),float)
    if (w<0).any() or not w.sum()>0:
        raise ValueError("配置权重非法")
    return w/w.sum()

class Pool:
    def __init__(self,cfg=None):
        config_dir=HERE.parent/"app" if HERE.name=="train-fast" else HERE
        self.cfg=json.loads((config_dir/"builds.json").read_text()) if cfg is None else cfg
        self.ids=np.array([p["id"] for p in self.cfg["pets"]])
        self.rules=Rules(self.ids)
        self.attributes=np.array([p["attributes"] for p in self.cfg["pets"]],np.float32)/150
        self.entries=[]
        self.choices=[]
        self.tiers=sorted(self.cfg["tiers"],key=lambda t:0 if t=="low" else int(t))
        for pet in self.cfg["pets"]:
            d=[]
            for v in pet["variants"]:
                d.append((len(self.entries),v["weight"]))
                for title in self.cfg["titles"]:
                    for tier in self.tiers:
                        cv=dict(v["cultivate"],titleId=title["id"],inscriptions=v["marks"][tier])
                        self.entries.append(dict(v,cultivate=cv))
            self.choices.append(d)
        self.move_ids=moves(self.entries)
        self.source_ids=sources()|{MOVED+m for m in self.move_ids}
        self.known_pets={*self.ids.tolist(),UNKNOWN_PET}
        self.pet_ids=np.array([x["petId"] for x in self.entries])
        self.items=sorted(map(int,self.cfg["medicines"]))

    def deal(self,rng,n,roster=None,levels=None,training=False):
        mix=self.cfg["tierMix"]
        choice=rng.choice(len(mix),n,p=probs(mix.values()))
        tier=np.empty((n,2),dtype=np.int32)
        for i,pair in enumerate(mix):
            a,b=pair.split("/")
            selected=choice==i
            tier[selected,0]=self.tiers.index(a)
            if b=="*" or b.endswith("+"):
                start=0 if b=="*" else self.tiers.index(b[:-1])
                tier[selected,1]=rng.integers(start,len(self.tiers),size=selected.sum())
            else:
                tier[selected,1]=self.tiers.index(b)
        flip=rng.integers(2,size=n).astype(bool)
        tier[flip]=tier[flip,::-1]
        t=np.zeros((n,2,105),np.int32)
        rows=t[:,:,:96].reshape(n,2,6,16)
        if roster is None:
            roster,levels=self.rules.draw(rng,n,6,self.cfg["shuffleRate"] if training else 0)
        titles=self.cfg["titles"]
        title=rng.choice(len(titles),(n,2),p=probs(i["weight"] for i in titles))
        for i,options in enumerate(self.choices):
            ix,weights=zip(*options)
            match=roster==i
            rows[...,0][match]=rng.choice(ix,match.sum(),p=probs(weights))
        rows[...,0]+=(len(self.tiers)*title+tier)[...,None]
        suits=self.cfg["suits"]
        t[:,:,96]=rng.choice(len(suits),(n,2),p=probs(i["weight"] for i in suits))
        glasses=self.cfg["goggles"]
        t[:,:,97]=rng.choice(list(map(int,glasses)),(n,2),p=probs(glasses.values()))
        r=self.cfg["resistance"]
        t[:,:,98]=r["completeImmunity"]
        t[:,:,99:]=[self.cfg["medicines"][str(k)] for k in self.items]
        high=rng.random((n,2))<r["highProbability"]
        for flag,key in enumerate(("normal","high")):
            desc=r[key]
            selected=high==flag
            pets=rows[selected]
            pets[...,1:4]=desc["damage"]
            for start,group in [(4,"control"),(10,"uncontrol")]:
                percentages=desc[group]
                if group=="control":
                    ids=np.array(list(map(int,r["frequency"])))
                    weights=probs(r["frequency"].values())
                else:
                    ids=np.array(r["weak"])
                    weights=np.ones(len(ids))
                order=(rng.exponential(size=(*pets.shape[:2],len(ids)))/weights).argsort(axis=-1)
                for k,level in enumerate(percentages):
                    pets[...,start+2*k]=ids[order[...,k]]
                    pets[...,start+2*k+1]=level
            rows[selected]=pets
        highest=rows[...,5:16:2]
        sm=np.array([s["id"] for s in suits])[t[:,:,96]]==476
        if not ((highest[sm]==highest[sm].max(-1,keepdims=True)).sum(-1)==1).all():
            raise ValueError("圣芒套控制和弱化六槽必须合计只有一个最高项")
        t=np.concatenate((t,np.broadcast_to(levels[:,None,:],(n,2,len(self.ids)))),axis=2)
        return t,np.array([0 if v=='low' else int(v) for v in self.tiers])[tier]

    def lineup(self,plan):
        out={"pvp":True,"medicines":{},"equip":{}}
        for key,r in zip(("side1","side2"),plan[:,:105].tolist()):
            out[key]=[]
            for j in range(6):
                row=r[16*j:16*j+16]
                v=self.entries[row[0]]
                resist=dict(damage=row[1:4],control=[row[i:i+2] for i in (4,6,8)],
                            uncontrol=[row[i:i+2] for i in (10,12,14)],completeImmunity=r[98])
                out[key].append(dict(v,cultivate=dict(v["cultivate"],resist=resist)))
            out["medicines"][key]=dict(zip(self.items,r[99:]))
            out["equip"][key]=self.cfg["suits"][r[96]]["parts"]+[r[97]]
        return out

class Arena:
    def __init__(self,pool,n,threads=None):
        if threads is None:
            threads=int(os.environ.get("THREADS",8))
        self.n=n
        self.pool=pool
        self.base=np.empty((n,D),np.float32)
        cols=D+2*(len(pool.ids)+len(pool.rules.other))
        self.x=np.empty((n,cols),np.float32)
        self.mask=np.empty((n,A),np.uint8)
        self.info=np.zeros((n,20),np.int32)
        lib=self.lib=ct.CDLL(str(HERE.parent/"build/libarena.dll"))
        if lib.arena_width()!=D: raise RuntimeError("请重编 arena，列数不一致")
        lib.arena_error.restype=ct.c_char_p
        lib.arena_new.argtypes=[ct.c_char_p,ct.c_int,ct.c_int]
        lib.arena_new.restype=ct.c_void_p
        lib.arena_delete.argtypes=[ct.c_void_p]
        lib.arena_delete.restype=None
        lib.arena_run.argtypes=[ct.c_void_p]*7
        self._strided=hasattr(lib,'arena_run_strided')
        if self._strided:
            lib.arena_run_strided.argtypes=[ct.c_void_p,ct.c_void_p,ct.c_void_p,ct.c_void_p,ct.c_void_p,ct.c_int,ct.c_void_p,ct.c_void_p]
        lib.arena_unknown.argtypes=[ct.c_void_p]
        lib.arena_unknown.restype=ct.c_char_p
        self.unknown={}
        self.ptr=lib.arena_new(json.dumps(dict(pool.cfg,entries=pool.entries,**tables(pool))).encode(),n,threads)
        if not self.ptr:
            raise RuntimeError(lib.arena_error().decode())

    def reset(self,plan,seeds):
        plan=np.ascontiguousarray(plan,dtype=np.int32)
        seeds=np.ascontiguousarray(seeds,dtype=np.uint32)
        end=105+len(self.pool.ids)
        if plan.shape not in ((self.n,2,end),(self.n,2,end+19)) or seeds.shape!=(self.n,):
            raise ValueError("批次大小不一致")
        self.board=plan[:,:,end:].copy()
        self.levels=plan[:,0,105:end].copy()
        self.x[:,D:]=self.pool.rules.public(self.levels)
        ix={p:j for j,p in enumerate(self.pool.ids)}
        pet_indices=np.array([ix[p] for p in self.pool.pet_ids])[plan[:,:,:96:16]]
        self.own_levels=np.take_along_axis(self.levels[:,None,:],pet_indices,axis=2)
        small=np.ascontiguousarray(plan[:,:,:105])
        self._run(small.ctypes.data,seeds.ctypes.data,None)

    def step(self,actions):
        actions=np.ascontiguousarray(actions,dtype=np.int32)
        if actions.shape!=(self.n,):
            raise ValueError("动作长度不一致")
        self._run(None,None,actions.ctypes.data)

    def _run(self,*inputs):
        is_reset=inputs[0] is not None
        if self._strided:
            if self.lib.arena_run_strided(self.ptr,*inputs,self.x.ctypes.data,self.x.shape[1],self.mask.ctypes.data,self.info.ctypes.data):
                raise RuntimeError(self.lib.arena_error().decode())
        else:
            if self.lib.arena_run(self.ptr,*inputs,self.base.ctypes.data,self.mask.ctypes.data,self.info.ctypes.data):
                raise RuntimeError(self.lib.arena_error().decode())
        if found:=self.lib.arena_unknown(self.ptr): self.report(json.loads(found))

        if is_reset or (self.info[:,0]==0).all():
            if not self._strided:
                self.x[:,:D]=self.base
            rows=np.arange(self.n)
            if self.board.size:
                self.x[:,BOARD:BOARD+19]=self.board[rows,self.info[:,1]]
            level=self.own_levels[rows,self.info[:,1]]
            self.x[:,174:992:144]=level/12
            self.x[:,175:992:144]=level<0
        else:
            alive=np.flatnonzero(self.info[:,0]==0)
            if len(alive):
                if not self._strided:
                    self.x[alive,:D]=self.base[alive]
                sides=self.info[alive,1]
                if self.board.size:
                    self.x[alive,BOARD:BOARD+19]=self.board[alive,sides]
                level=self.own_levels[alive,sides]
                self.x[alive,174:992:144]=level/12
                self.x[alive,175:992:144]=level<0

    def report(self,found):
        """词表外的编号已落到未知行，对局照常。次数累计，新编号当场报警。"""
        for key,(count,where) in found.items():
            if key not in self.unknown:
                print('报警 词表外编号',key,'出处',where,'；重跑 collect32.py 收编',file=sys.stderr,flush=True)
            old=self.unknown.get(key,(0,where))
            self.unknown[key]=(old[0]+count,old[1])

    @staticmethod
    def missing(envs):
        """本进程到现在为止遇到的词表外编号：总次数，和每个编号的次数、出处。0 次也照写。"""
        ids={}
        for e in envs:
            for key,(count,where) in e.unknown.items(): ids[key]=[ids.get(key,[0])[0]+count,where]
        return dict(count=sum(v[0] for v in ids.values()),ids=ids)

    def close(self):
        if self.ptr:
            self.lib.arena_delete(self.ptr)
            self.ptr=None
    def __enter__(self):
        return self
    def __exit__(self,*args):
        self.close()
