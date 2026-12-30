"""与原版 Policy 的 CPU 无缓存前向对应。仅解析该发布权重的 FP16 连续张量。"""
import collections
import io
import math
import pickle
import zipfile
import numpy as np
import schema21 as layout

def load_checkpoint(file):
    def tensor(buf,offset,size,stride,grad,hooks,*unused):
        a=np.frombuffer(buf,dtype='<f2',count=math.prod(size),offset=offset*2).reshape(size)
        if any(d>1 and b!=2*s for d,b,s in zip(size,a.strides,stride,strict=True)):
            raise ValueError('权重步长异常')
        return a.astype(np.float32)
    types={('torch._utils','_rebuild_tensor_v2'):tensor,('collections','OrderedDict'):collections.OrderedDict,
           ('torch','HalfStorage'):np.float16}
    class Reader(pickle.Unpickler):
        def find_class(self,module,name):
            return types[module,name]
        def persistent_load(self,k):
            tag,dtype,idx,device,n=k
            if tag!='storage' or dtype is not np.float16 or device!='cpu' or not str(idx).isdigit():
                raise ValueError('权重类型异常')
            raw=z.read(prefix+'data/'+str(idx))
            if len(raw)!=2*n:raise ValueError('权重长度异常')
            return raw
    with zipfile.ZipFile(file) as z:
        name,=[p for p in z.namelist() if p.endswith('/data.pkl')]
        prefix=name[:-len('data.pkl')]
        if z.read(prefix+'byteorder')!=b'little':raise ValueError('权重字节序异常')
        return Reader(io.BytesIO(z.read(name))).load()

def vocabulary(pool,previous):
    def append(key,items):
        old=list(previous[key])
        return old+sorted(set(map(int,items))-set(old))
    return dict(pets=append('pets',pool.known_pets),moves=append('moves',pool.move_ids),
                sources=append('sources',pool.source_ids))

def silu(x):
    with np.errstate(over='ignore'):return x/(1+np.exp(-x))
def softmax(x):
    e=np.exp(x-x.max(-1,keepdims=True))
    return e/e.sum(-1,keepdims=True)
def cat(*xs):return np.concatenate(xs,axis=-1)
def seq(*xs):return np.concatenate(xs,axis=1)
def gelu(x):
    # 标准正态分布的精确 erf 形式。NumPy 没有内置 erf。
    e=np.fromiter(map(math.erf,(x/math.sqrt(2)).flat),np.float32,count=x.size)
    return x*.5*(1+e.reshape(x.shape))

class Policy:
    def __init__(self,shape,vocab,weights):
        self.d,self.layers,self.heads=shape
        self.w=weights
        if any(k.startswith('critic.') for k in weights):raise ValueError('需要独立价值网络')
        self.lookup={}
        for k,ids in vocab.items():
            ids=np.array(ids,dtype=np.int64)
            order=ids.argsort()
            self.lookup[k]=ids[order],order
    def embed(self,x,kind,scale):
        ids,order=self.lookup[kind]
        v=np.rint(x*scale).astype(np.int64)
        pos=np.minimum(np.searchsorted(ids,v),len(ids)-1)
        if not (ids[pos]==v).all():raise ValueError('编号不在模型词表里 '+kind)
        key='public.sources' if kind=='sources' else kind
        return self.w[key+'.weight'][order[pos]]
    def linear(self,key,x):
        y=x@self.w[key+'.weight'].T
        if key+'.bias' in self.w:y+=self.w[key+'.bias']
        return y
    def norm(self,key,x):
        a=x-x.mean(-1,keepdims=True)
        return a/np.sqrt((a*a).mean(-1,keepdims=True)+1e-5)*self.w[key+'.weight']+self.w[key+'.bias']
    def encode(self,x):
        n,t,d=x.shape
        for i in range(self.layers):
            k=f'encoder.{i}.'
            qkv=self.linear(k+'qkv.1',self.norm(k+'qkv.0',x))
            q,r,v=qkv.reshape(n,t,3,self.heads,d//self.heads).transpose(2,0,3,1,4)
            h=softmax((q@r.swapaxes(-2,-1))/math.sqrt(d//self.heads))@v
            x=x+self.linear(k+'proj',h.transpose(0,2,1,3).reshape(n,t,d))
            x=x+self.linear(k+'mlp.3',gelu(self.linear(k+'mlp.1',self.norm(k+'mlp.0',x))))
        return self.norm(f'encoder.{self.layers}',x)
    def public(self,x,team,moves,seen,bags):
        n=len(x)
        def proj(k,x):return self.linear('public.'+k,x)
        r=x[:,layout.ROWS:layout.BOARD].reshape(n,layout.LIMIT,layout.WIDTH)
        ids=r[:,:,2].astype(np.int64)+65536*r[:,:,12].astype(np.int64)
        code=self.embed(ids,'sources',1)
        z=r/np.array([9,1,1,1,5,5,32,20,6,65535,65535,65535,1,63],np.float32)
        z[:,:,[2,12]]=0
        z[:,:,5]=np.log1p(np.maximum(r[:,:,5],0))
        z[:,:,6]=np.arcsinh(r[:,:,6])
        side=r[:,:,1:2]
        grouped=cat(1-side,side)*(r[:,:,0:1]>0)
        pooled=grouped.transpose(0,2,1)@silu(code+proj('effect',z))
        rows=(proj('effect_out',pooled)+np.pad(pooled,((0,0),(0,0),(0,self.d-pooled.shape[-1]))))/4
        timers=x[:,layout.CLOCK:layout.ACTION].reshape(n,2,45)
        actions=x[:,layout.ACTION:layout.KNOWN].reshape(n,5,10)
        known=x[:,layout.KNOWN:layout.TOTAL].reshape(n,6,55)
        skills=team[:,:,48:138].reshape(n,6,5,18)
        fraction=skills[...,2:3]/np.maximum(skills[...,3:4],1/40)
        bench=(silu(moves)*fraction).mean(2)*self.w['public.bench']*(1-team[:,:,3:4])
        scale=np.array([1,1,500,500]+[5]*45+[10]*5+[3000],np.float32)
        enemy=proj('last',known/scale)+(silu(seen)*known[:,:,49:54,None]).sum(2)*self.w['public.uses']/5
        board=x[:,layout.BOARD:layout.BOARD+1]
        field=proj('draft',board)+(bags*self.w['public.groups']).sum(1)*board
        field+=proj('count',x[:,layout.TOTAL:layout.ROWS]/layout.LIMIT)
        return field[:,None],proj('timers',timers/5)+rows,bench,enemy,proj('actions',actions)
    def __call__(self,x,mask,bp=False):
        n=len(x)
        linear=self.linear
        def pet(x):return self.embed(x,'pets',5000)
        def move(x):return self.embed(x,'moves',40000)
        def head(k,x):return linear(k+'.2',silu(linear(k+'.0',x)))[...,0]
        rules=linear('rules.2',silu(linear('rules.0',x[:,layout.D:].reshape(n,-1,2))).mean(1,keepdims=True))
        if bp:
            z=x[:,16:160].reshape(n,24,6)
            pets=linear('bp',z)+pet(z[:,:,0])
            field=linear('field',np.pad(x[:,:3],((0,0),(0,97))))[:,None]
            h=self.encode(seq(rules,field,pets)+self.w['types'])
            logits=np.pad(head('score',h[:,2:14]),((0,0),(0,6)))
        else:
            team=x[:,128:992].reshape(n,6,144)
            foe=x[:,1088:1376].reshape(n,6,48)
            skills=team[:,:,48:138].reshape(n,6,5,18)
            used=foe[:,:,8:].reshape(n,6,5,8)
            ctx=cat(x[:,1456:1468].reshape(n,6,2),x[:,1473:1479,None])
            moves=linear('move',skills)+move(skills[...,0])
            own=linear('own',cat(team[:,:,:48],ctx))+moves.mean(2)
            seen=linear('shown',used)+move(used[...,0])
            enemy=linear('enemy',foe[:,:,:8])+(seen*(used[...,0:1]>0)).sum(2)/5
            bag=self.embed(x[:,layout.BOARD+1:layout.BOARD+19],'pets',1)
            bags=np.stack([v.mean(1) for v in np.split(bag,[3,6],axis=1)],axis=1)
            df,ds,do,de,da=self.public(x,team,moves,seen,bags)
            pets=seq(own+do+pet(team[:,:,0]),enemy+de+pet(foe[:,:,0]))
            active=(moves*team[:,:,3,None,None]).sum(1)+linear('matchup',x[:,1468:1473,None])
            status=linear('status',cat(x[:,20:32].reshape(n,2,6),x[:,32:122].reshape(n,2,45)))
            field=linear('field',cat(x[:,:20],x[:,1376:1456]))[:,None]+rules
            h=self.encode(seq(field+df,status+ds,pets,active+da,linear('drug',x[:,122:128,None]))+self.w['types'])
            logits=head('score',seq(h[:,15:20],h[:,3:9],h[:,20:26],h[:,:1]))
        return softmax(np.where(mask,logits,-np.inf)),np.tanh(head('value',h[:,0]))
