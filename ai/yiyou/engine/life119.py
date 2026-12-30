"""只读已结束回合的公开信息。模拟器输出不参与次数判定。"""
from hud110 import SIDES

ONCE = {3586:'圣战祝福',3577:'圣光祝福',3311:'首次复活',3739:'重生',
        4648:'首次保命',4586:'空元之渎',3467:'首次保命',5000:'轮回',
        4912:'渐烬保命',4915:'事象观测'}


def war_blessing(previous,truth,rec,side,hit):
    # 1171：致死可能来自红伤前的吸取。血色风暴只强化自己、回半血、加盾。
    # 同一对精灵，净回超过半血且攻击方多于三项强化同时归零，
    # 不能由 26057 或战之狂热的随机三项 -1 解释。只用两次公开结算。
    if not previous or rec.get('replacements') or type(hit) is not int or not 0<hit<280:
        return False
    foe=next(s for s in SIDES if s!=side)
    actions=rec['actions']
    if len(actions)!=2 or actions[0].get('side')!=foe or not actions[0].get('skill_id'):
        return False
    if actions[1].get('side')!=side or actions[1].get('skill_id')!=26057:
        return False
    if any(previous[s]['pet_id']!=truth[s]['pet_id'] or not previous[s]['hp'] for s in SIDES):
        return False
    mx=truth[side].get('max_hp')
    if not mx or mx!=previous[side].get('max_hp') or truth[side]['hp']-previous[side]['hp']<=mx//2:
        return False
    old=previous[foe].get('stages',{})
    now=truth[foe].get('stages',{})
    return (len(old)==len(now)==6 and sum(x>0 for x in old.values())>3
            and all(now.get(k)==min(x,0) for k,x in old.items()))


def reserve_value(raw):
    h=raw.get('reserve_hp')
    if (isinstance(h,list) and len(h)==5 and all(type(n) is int and 0<=n<100000 for n in h)
            and h[3]<=h[4] and (h[4]>0 or not any(h))):
        return h[3]
    return None


class Lives:
    def __init__(self, battle):
        begin=next(x for x in battle['events'] if x['type']=='battle_begin')
        self.role={s:1 if begin[s+'_pet']==4950 else 2 for s in SIDES}
        self.used={}
        self.unclear=set()
        self.reserve={}
        self.last_turn=None
        self.last_state=None
        self.role_uncertain=set()

    def publish(self,current,state):
        for side,p in state.items():
            if p['pet_id']!=4950:continue
            hp=reserve_value(current[side])
            if hp is None:continue
            value=p['published_reserve']=dict(hp=hp)
            key=(side,4950)
            if key not in self.role_uncertain and key not in self.unclear and self.reserve.get(key)==hp:
                value['role']=self.role[side]

    def warning(self,state):
        return '、'.join(SIDES[s]+'的第二条命没确定' for s,p in state.items()
                        if p.get('hp') and (s,p.get('pet_id')) in self.unclear)

    def settle(self,rec,before,truth,notes):
        last=self.last_state if self.last_turn==rec['turn']-1 else None
        self.last_turn,self.last_state=rec['turn'],truth
        for side,p in truth.items():
            pid=p['pet_id']
            if not p['hp'] or (pid!=4950 and pid not in ONCE):continue
            raw=rec['state'][side]
            key=(side,pid)
            t=rec['turn']
            signs={v['id']:v['lv'] for v in p.get('signs',[]) if not v.get('engine_mark')}
            buffs={v['id'] for v in raw.get('buffs',[]) if isinstance(v,dict) and 'id' in v}
            if pid==4950:
                reserve=reserve_value(raw)
                if reserve is not None:
                    # [20] 初值，[21..23] 各段后值，[24] 上限。全零表示副位已空。
                    swap=any(a.get('side')==side and a.get('skill_id')==38568 for a in rec['actions'])
                    if swap and self.reserve.get(key,True):self.role[side]=3-self.role[side]
                    if not reserve and self.reserve.get(key,True):
                        role=raw.get('takeover')
                        # 末格与首发身份、已执行的换位和本次接管矛盾时，只公布空缺。
                        # 保留原来的模拟校准路径，避免把未经确认的身份当作回执。
                        if type(role) is int and role in (1,2) and role!=3-self.role[side]:
                            self.role_uncertain.add(key)
                        self.role[side]=role if role in (1,2) else 3-self.role[side]
                    self.reserve[key]=reserve
                    self.unclear.discard(key)
                elif 62 in signs and 0<signs[62]<3:
                    if self.reserve.get(key,True):self.role[side]=3-self.role[side]
                    self.reserve[key]=0
                elif key not in self.reserve or self.reserve[key]:
                    self.role_uncertain.add(key)
                    self.unclear.add(key)
                    continue
                n=self.reserve[key]
                p['life119']=dict(spent=not n,role=self.role[side],reserve=n)
                notes.append(SIDES[side]+('副位 '+str(n) if n else '副位已空'))
                continue

            previous=before.get(side,{})
            for a in rec.get('replacements',[])+rec['actions']:
                if a.get('side')==side and a.get('to_pet_id')==pid:
                    previous=a.get('arrival') or {}
            if previous.get('pet_id')!=pid:previous={}
            hp=previous.get('hp')
            shield=previous.get('shield',0)
            mx=p.get('max_hp')
            hit=next((a.get('hurt') for a in rec.get('results',[]) if a.get('side') in SIDES and a['side']!=side),None)
            lethal=(type(hit) is int and type(hp) is int and hp>0 and type(shield) is int
                    and hit>=hp+shield and hit>0)
            # 3020 是减伤，不能拿它判断祝福。免死图标必须正向出现才证明还有次数。
            unspent={3586:3021,3577:3006,3739:3183,3311:2688}.get(pid) in buffs
            sure=(pid==3311 and (signs.get(227,0)>=100 or 2690 in buffs)
                  or pid==3586 and not unspent and war_blessing(last,truth,rec,side,hit)
                  or pid==4648 and mx and p.get('shield')==p.get('const_shield')==mx
                  or pid==3577 and hp==0
                  or pid==4586 and mx and previous.get('max_hp')==mx+200
                  or pid in (3577,4586,3467) and p['hp']==1 and hp!=1)
            if (pid==4915 and 185 in signs) or (pid==4912 and signs.get(180,0)>0):
                unspent=True
            if sure or (lethal and not unspent):
                self.used.setdefault(key,t)
                self.unclear.discard(key)
            elif key not in self.used:
                if unspent:self.unclear.discard(key)
                elif hp is None or hit is None or (pid==3586 and mx and p['hp']<=mx//2 and hp!=p['hp']):
                    self.unclear.add(key)
            # 不明时撤回本地推演擅自消耗的次数，同时隐藏胜率，不能声称还有一次。
            spent=key in self.used
            p['life119']=dict(spent=spent)
            if key in self.unclear:notes.append(SIDES[side]+'的第二条命没确定')
            elif spent:notes.append(SIDES[side]+ONCE[pid]+'已用')
            else:notes.append(SIDES[side]+ONCE[pid]+'未见触发')
