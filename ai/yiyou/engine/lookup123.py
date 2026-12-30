"""Load marks.json once. All vectors use 2503 order including HP."""
def lookup(data, pet_id, hp_sum, attack=None):
    pet=data['pets'].get(str(pet_id),{})
    idx=attack or pet.get('attack')
    rows=data['by_hp'].get(str(hp_sum),{}).get('rows',())
    extra=_exclusive(data,int(pet_id),int(hp_sum))
    if extra:rows=list(rows)+extra
    if not rows:return []
    values=[(v,ids,a if idx==1 else s if idx==3 else (a+s)/2) for v,ids,a,s in rows]
    z=sum(t[2] for t in values)
    return [(v,ids,w/z) for v,ids,w in values]

import json
from pathlib import Path
from functools import lru_cache
from itertools import combinations_with_replacement

@lru_cache(maxsize=1)
def parameters():
    return json.loads(Path(__file__).with_name("panel-params.json").read_text(encoding="utf-8"))

def _eff(effects):
    return {(int(e['status']),int(e['effect_id'])):tuple(e['args']) if 'args' in e else ()
            for e in effects if isinstance(e,dict)} | {
                (int(s),int(k)):tuple(a) for e in effects if not isinstance(e,dict) for s,k,a in (e,)}

def naked(race,nature,ev,dv=31,level=100):
    mult=parameters()['nature'][str(nature)]
    return [((8*x+4*dv+ev[i])*level+400*(10+level))//400 if i==0 else
            ((8*x+4*dv+ev[i])*level+2000)*mult[i]//40000 for i,x in enumerate(race)]

def panel_base(pet_id,nature,ev,effects,cloth,dv=31,level=100,annual=10,hp_cap=None,extra=None):
    """2503 order. Return pre-inscription panel, then raw packet defense."""
    pid=str(pet_id)
    db=parameters()
    race=db['race'][pid]
    eff=_eff(effects)
    raw=naked(race,nature,ev,dv,level)
    awake=db['awake'].get(pid)
    if awake and (5,awake[0]) in eff:
        race=awake[1]
    base=naked(race,nature,ev,dv,level)
    # 圣光灵神特训与合剂共用上限。继承到 SP 是样本推断。
    cap=(32 if pid in ('3311','13311') else 20) if hp_cap is None else hp_cap
    adds=[[annual+cap]+[annual]*5]
    if extra is not None:adds.append(extra)
    for key in ((7,171),(8,247)):
        if key in eff:adds.append(eff[key][:6])
    for item in set(cloth):
        key=str(item)
        if key in db['equip'] and all(part in cloth for part in db['suits'].get(key,())):
            adds.append(db['equip'][key])
    if any(len(a)!=6 for a in adds):raise ValueError('incomplete panel effects')
    return [sum(xs) for xs in zip(base,*adds)],raw[2]

def _pack(v,shield=False):
    # Radix 1024 holds three marks without carry. 玄武 only uses non-HP columns here.
    hp,a,_,s,d,z=v
    return (0 if shield else hp)<<40 | a<<30 | s<<20 | d<<10 | z

def complete_defense(data,pet_id,max_hp,stats,nature,ev,effects,cloth,dv=31,level=100,**bonuses):
    """Visible own pet only. Empty list = unresolved. No data mutation. Six-vectors include gear."""
    if len(stats)!=5 or len(ev)!=6 or not any(stats):return []
    base,raw=panel_base(pet_id,nature,ev,effects,cloth,dv,level,**bonuses)
    if stats[1]!=raw:return []
    goal=[x-y for x,y in zip([max_hp,*stats],base)]
    goal[2]=0
    shield=int(pet_id)==4995 and (5,2553) in _eff(effects)
    if min(goal)<0 or max(goal)>=1024:return []
    # Reject impossible individual marks before building a compact complement table.
    vs={}
    for k,m in data['marks'].items():
        v=m['v']
        if m['pets'] and int(pet_id) not in m['pets']:continue
        if v[0]<=goal[0] and v[1]<=goal[1] and v[3]<=goal[3] and v[4]<=goal[4] and v[5]<=goal[5]:
            vs.setdefault(tuple(v),int(k))
    singles={}
    for v,k in vs.items():singles.setdefault(_pack(v,shield),[]).append((k,v))
    target=_pack(goal,shield)
    out={}
    for x,y in combinations_with_replacement(singles,2):
        rest=target-x-y
        if rest not in singles:continue
        for i,a in singles[x]:
            for j,b in singles[y]:
                for k,c in singles[rest]:
                    vec=tuple(map(sum,zip(a,b,c)))
                    if vec in out:continue
                    panel=[u+v for u,v in zip(base,vec)]
                    if shield:panel[0]+=(panel[2]+panel[4])*15//100
                    if panel[:2]+panel[3:]!=[max_hp,stats[0],*stats[2:]]:continue
                    out[vec]=dict(panel=panel,marks=list(vec),ids=sorted((i,j,k)),defense=panel[2])
    return sorted(out.values(),key=lambda r:r['defense'])

from itertools import product
from collections import defaultdict
from math import prod

@lru_cache(maxsize=1)
def _index():
    return json.loads(Path(__file__).with_name('index123.json').read_text(encoding='utf-8'))

def prepare(data):
    """Run once after json.load. Keep caches outside serialised v1 fields."""
    if getattr(prepare,'current',None) is data:return
    index=_index()
    owners=defaultdict(list)
    for i,m in data['marks'].items():
        for pid in m['pets']:owners[pid].append(int(i))
    special=defaultdict(list)
    for bucket in data['by_hp'].values():
        for row in bucket['rows']:
            v=row[0]
            special[4661,sum(v)].append(row)
            special[4995,20*v[0]+3*(v[2]+v[4])].append(row)
    # 4995 has an exclusive inscription. Index its combinations for the opening effect.
    for eid in owners.get(4995,()):
        valid=[int(i) for i,m in data['marks'].items() if not m['pets'] or 4995 in m['pets']]
        projected={}
        for i in valid:
            v=data['marks'][str(i)]['v']
            key=20*v[0]+3*(v[2]+v[4])
            if key not in projected or sum(v)>sum(data['marks'][str(projected[key])]['v']):projected[key]=i
        choices={}
        for (x,i),(y,j) in combinations_with_replacement(projected.items(),2):
            choices.setdefault(x+y,(eid,i,j))
        for ids in choices.values():
            row=_extra_row(data,ids)
            v=row[0]
            special[4995,20*v[0]+3*(v[2]+v[4])].append(row)
    # transform table is built at load, never during posterior updates
    prepare.index=index
    prepare.special=special
    prepare.owners=owners
    prepare.current=data

def _extra_ids(data,pid,h,full):
    prepare(data)
    ex=prepare.owners.get(pid,())
    if not ex:return
    idx=_index()
    marks=data['marks']
    for n in (1,2,3):
        for t in combinations_with_replacement(ex,n):
            rest=h-sum(marks[str(k)]['v'][0] for k in t)
            if n==3:
                if not rest:yield t
            elif n==2:
                for i in idx['groups'].get(str(rest),()):yield (*t,i)
            elif full:
                for a,aa in idx['groups'].items():
                    if int(a)*2>rest:continue
                    bb=idx['groups'].get(str(rest-int(a)),())
                    for i,j in product(aa,bb):
                        if aa is not bb or i<=j:yield (*t,i,j)
            else:
                for ij in idx['pairs'].get(str(rest),()):yield (*t,*ij)

def _vector(data,ids):
    return list(map(sum,zip(*(data['marks'][str(k)]['v'] for k in ids))))

def _extra_row(data,ids):
    v=_vector(data,ids)
    weights=_index()['weights']
    scale=(1+data['hist'].get(str(v[0]),0))/(sum(data['hist'].values())+len(data['by_hp']))
    return [v,ids,*[prod(weights[str(i)][j] for i in ids)*scale for j in (0,1)]]

def _exclusive(data,pid,h):
    return [_extra_row(data,t) for t in _extra_ids(data,pid,h,False)]

def all_triples(data,pet_id,hp_sum):
    """Exact lazy expansion. No dominance cuts. Duplicate stat aliases share one witness."""
    idx=_index()
    groups=idx['groups']
    for a,b,c in idx['partitions'].get(str(hp_sum),()):
        for i,j,k in product(groups[str(a)],groups[str(b)],groups[str(c)]):
            if (a==b and i>j) or (b==c and j>k):continue
            yield _extra_row(data,(i,j,k))
    for t in _extra_ids(data,int(pet_id),int(hp_sum),True):yield _extra_row(data,t)

def lookup_special(data,pet_id,max_hp,base,attack=None):
    """base includes bonuses and gear, excludes marks and opening soul effects."""
    pid=int(pet_id)
    prepare(data)
    if pid==4661:
        keys=range(2*max_hp-sum(base),2*max_hp-sum(base)+2)
    elif pid==4995:
        lo=20*(max_hp-base[0])-3*(base[2]+base[4])
        keys=range(lo,lo+20)
    else:return lookup(data,pid,max_hp-base[0],attack)
    idx=attack or data['pets'].get(str(pid),{}).get('attack')
    values=[(v,ids,a if idx==1 else s if idx==3 else (a+s)/2) for key in keys
            for v,ids,a,s in prepare.special.get((pid,key),())]
    z=sum(x[2] for x in values)
    return [(v,ids,w/z) for v,ids,w in values]
