"""2595 的来源编号是相对持有者的阵营，不是词条号。只接已核实的组合。"""
import json

# (sp_type, source_type, source_id) -> 客户端 buff。1 回合，2 次数，1001 下回合。
GROUPS = {
    (1,1,1): {5,6,58,85,218,491,813},
    (1,1,2): {163,570,810},
    (2,1,1): {347,398,582,614,800},
    (1001,1,1): {13,87,135,169,170,208,238,822,827,830},
    (1001,1,2): {774,784,820,829},
    (1001,2,1): {3004,3005},
}
SCALED={87,135,169,238,491,774,830}
SIDES=('player','enemy')
# 官方 effect_des 写明「该状态下精灵无法行动」的异常，同引擎 is_control_abnormal_status。
# 狂信(41) 要看对面是不是信仰对象，3 号是寄生标记，都不在内。
CONTROL={0,6,7,8,9,15,19,22,23,27,39,40}
# battle_items.max_count 各为 5。按本席完整回执重算，重复快照不会多扣。
RESCUE={300749:'修',300750:'龙',300751:'雷诺'}


def rescue(history,legal):
    left=dict.fromkeys(RESCUE,5)
    for rec in history:
        for a in rec.get('actions',[]):
            if isinstance(a,dict) and a.get('side')=='player' and a.get('item_id') in left:
                item=a['item_id']
                left[item]=max(0,left[item]-1)
    return left,[a for a in legal if left.get(a.get('item_id'))!=0]


NO_RED=set()

def catalog(db):
    """官方分类，及能穿攻击免疫、强制执行或在无效时另有收益的招式。"""
    load_fallback(db)
    NO_RED.clear()
    info=dict(db.execute('select id,info from effect_info'))
    counts=dict(db.execute('select id,args_num from effect_info'))
    result={}
    for mid,category,raw,params in db.execute('select id,category,side_effect,side_effect_arg from moves'):
        try: ids=json.loads(raw or '[]')
        except ValueError:continue
        if not isinstance(ids,list) or any(type(i) is not int for i in ids):continue
        # 同号效果也能施加睡眠或其他异常。只放行实战证实的空定分支。
        if 2430 in ids:
            try:
                args=json.loads(params or '[]')
                pos=sum(counts[i] for i in ids[:ids.index(2430)])
                if isinstance(args,list) and args[pos:pos+counts[2430]]==[40]:NO_RED.add(mid)
            except (ValueError,KeyError,TypeError):pass
        text=' '.join(info.get(i) or '' for i in ids)
        # 2380 登记的是后续致命一击的次数，本招没有强制执行权。
        force=any('强制执行' in (info.get(i) or '') for i in ids if i!=2380)
        result[mid]=(category,'无视攻击免疫' in text or '无视对手攻击免疫' in text,
                     force,'技能无效时' in text)
    return result


# 只接有真包和原文的 (编号、来源、宿主、形状)。首位由每轮原包验证，
# 1001 的 extra=1 常在扣减中途出现，data[0] 还是扣减前的数，不能据此续杯。
PASSIVE={
    2328:None,2329:None,2330:None,2331:None,  # 晨曦 447，套装插件已经处理
    3002:3577,3003:3577,3018:3586,3019:3586,3999:4468,4000:4468,4001:4468,
    4066:4500,4067:4500,4068:4500,
    2966:3541,3115:3673,3183:3739,3204:3425,3234:3788,3235:3788,
    3862:4358,3863:4358,4057:4510,4109:4554,4110:4554,4111:4554,
    4200:3613,4201:3613,4202:3613,4342:4676,4350:4717,4416:3896,
    4206:4622,  # 魂印 2217，烧伤时才封恢复
    4432:4766,4433:4766,4434:4766,4621:4942,
}
# 末尾的服务器标记只检查布局，不拿来加回合。0 表示来源不限制精灵。
ROUNDS={
    425:(4971,1),  # 万变藏机 1284 在施放方，不是本方被封
    71:(0,7),76:(4717,7),404:(3673,3),419:(3788,2),433:(4706,1),651:(0,2),802:(0,3),
    104:(0,2),127:(0,2),180:(0,3),201:(4865,2),269:(4865,1),333:(0,3),
    379:(4004,3),489:(4903,2),340:(3516,3),542:(4187,3),546:(4766,3),646:(0,5),756:(4706,2),848:(4903,3),
    68:(4865,2),154:(0,3),308:(4942,3),353:(3847,2),369:(3541,5),
    440:(0,4),539:(0,4),575:(3896,1),643:(4554,4),819:(0,7),861:(3711,1),899:(4950,1),
}
CHARGES={230:4995,242:4947,573:4004,116:0,274:0,292:4706,352:0,370:3541,641:4554,801:4706,841:4950,870:3847,875:3541}
SPIRIT={4147:4586,4258:4661,4443:3516,4590:4004,4591:4004,4593:4004,4462:3524,4463:3524,4415:3896,694:4554}
BOOK=(4554,4549,4550,4551,4552,4553)
NEXT={3020:3586,3122:3739,4508:4865,4513:4865,4510:4865,4515:4361,3933:3847,3121:3847,
      3203:3425,2809:3425,4298:4676}
COUNTED=set(CHARGES)|set(SPIRIT)|{743}


def live_effect(i,key,n,d,b,pet,other):
    z=b.get('extra')
    if not (type(z) is int and 0<=n<10000 and isinstance(d,list) and d and
            all(type(x) is int and -10000<x<10000 for x in d)):
        return None
    # 4921 抗性槽触发的封技在受限者一侧，2226 的免攻次数在持有者一侧。
    if n==1 and z==0 and d==[n]:
        if i in (4585,4586) and key==(1001,2,2) and other==4921:return n,None
        if i==743 and key==(2,1,1):return n,None
    if key==(1001,1,1) and i==108 and pet==3788 and 0<n<=2 and d==[n,3] and z in (0,3):
        return n,None
    if key==(1001,2,1) and i in (4547,4548) and pet==4902 and n==1 and d==[1] and z==0:
        return n,None
    if key==(1,2,1) and i==4210 and pet==3941 and 0<n<=2 and d==[n] and z==0:
        return n,None
    if key==(3,2,1) and n==z==0:
        if i in PASSIVE and PASSIVE[i] in (None,pet) and d==[1]:
            return 0,None
        if i==4464 and pet==3524 and len(d)==1 and 0<=d[0]<=50 and not d[0]%10:
            return 0,d[0]
    if key==(1001,2,1) and (NEXT.get(i)==pet or i==4515):
        if i in (3020,3122) and n==1 and z in (0,2) and d==[1,2]:return n,None
        if i in (4508,4513):
            if 0<=n<=2 and z in (0,1) and d==[n+z,1]:return n,d[1]
        elif i in (4510,4515,4298):
            if n<=1 and z in (0,1) and d==[n+z]:return n,None
        elif n==1 and z in (0,2) and d=={3121:[1,1,2],3933:[1,2],3203:[1,2],2809:[1,2,2]}.get(i):
            return n,d[1] if i in (3121,2809) else None
    if i==242 and key==(1002,1,1) and pet==4947 and n==1 and z==0 and len(d)==1 and d[0]>0:return n,d[0]
    if not n or d[0]!=n:return None
    if i==650 and key==(1001,1,1) and pet==4586 and z in (0,3) and len(d)==3 and d[2]==3 and d[1]>0:return n,d[1]
    if i in (4058,4604,4605) and key==(1,2,1) and not z and len(d)==1 and n<=2:return n,None
    if i==860 and key==(1,1,2) and not z and len(d)==1:return n,None
    if i==847 and key==(1,1,2) and not z and len(d)==3 and 0<d[1]<=100 and 0<=d[2]<=41:return n,d[1:]
    if i in (9,74) and key==(1,1,2) and z==0 and len(d)==2 and 1<d[1]<=100:return n,d[1]
    if i==434 and pet==4361 and key==(1001,1,1) and z in (0,3) and len(d)==3 and d[2]==3 and 0<d[1]<=100:return n,d[1]
    if i==750 and key==(1001,1,1) and z==3 and d==[n,z]:return n,None
    if i==782 and key==(1001,1,2) and z in (0,3) and d==[n,3] and other==3516:return n,None
    if i==332 and key==(1001,1,1) and z in (0,2) and d==[n,2] and pet==4865:return n,None
    if i in (342,390,874) and key==(1001,1,1) and z in (0,n+1) and len(d)==3 and d[2]==n+1 and d[1]>0:
        if (i in (342,390) and pet==4950) or (i==874 and pet==3541):return n,d[1]
    if z:return None
    if i==781 and key==(1,1,2) and len(d)==1 and other==4125:return n,None
    if i==352 and key==(2,1,2) and len(d)==1 and other==4354:return n,1110
    if i in (749,712) and key==(1,1,2) and len(d)==2 and 0<d[1]<=50:return n,d[1]
    
    if i==641 and pet==4622 and key==(2,1,1) and len(d)==2 and n<=2 and d[1]==200:
        return n,d[1]
    if i in CHARGES and key==(2,1,1) and CHARGES[i] in (0,pet):
        if i==801:return (n,d[1:]) if len(d)==3 and 0<d[1]<=100 and 0<=d[2]<=41 else None
        if i in (370,641,573):
            if len(d)==2 and d[1]>0:return n,d[1]
        elif len(d)==1:return n,None
    if i in SPIRIT and key==(2,2,1) and SPIRIT[i]==pet:
        if i in (4443,4590,4591,4593) and n!=1:return None
        if i==694:
            if d==[1,1]:return n,d[1]
        elif len(d)==1:return n,None
    if key==(1,2,1) and d==[n]:
        if i==4630 and pet==4950 and n<=2:return n,None
        if i in BOOK and pet==4903 and n<=2:return n,None
        if i in (2536,3384) and pet==4950:return n,None
    if key==(1,2,2) and d==[n]:
        if i==2534:return n,None
        if i in (4297,4340,4341) and other==4676:return n,None
    if key==(1,1,1) and i in ROUNDS:
        pid,size=ROUNDS[i]
        if pid not in (0,pet) or len(d)!=size:return None
        if i==819:
            # 2595 缺 2320 的第八参，按官方技能唯一匹配的六维签名补齐，不能把速度当封攻时长。
            tail=FALLBACK.get((pet,tuple(d[1:])))
            return (n,d[1:]+[tail]) if tail else None
        if i in (71,76) and (not any(d[1:]) or any(abs(k)>6 for k in d[1:])):return None
        if i==404 and not (0<d[1]<=100 and 0<d[2]<=5):return None
        if i==802 and (pet not in (4706,4995) or not 0<d[1]<=100 or not 0<=d[2]<=41):return None
        if i in (419,651) and d[1]<=1:return None
        if i==379 and not (0<=d[1]<=41 and d[2]>1):return None
        if i in (68,308,643,489) and not 0<d[1]<=100:return None
        if i==68 and d[1]!=100:return None
        if i in (369,440,154) and not (0<d[1]<=100 and 0<=d[2]<=41):return None
        if i in (104,127,180,201,333,340,539,542,546,646,756,848) and not all(v>0 for v in d[1:]):return None
        if i==646 and d[-1]!=100:return None
        if i==340 and d[1]>41:return None
        if i==201 and d[1]>100:return None
        if i in (308,643,369,440) and min(d[3:] or d[2:])<=0:return None
        if i==353 and not 0<d[1]<=1000:return None
        return n,d[1:] if size>2 else d[1] if size>1 else None
    return None


# 官方 moves 38392、29102 和 effectInfo 2320；同一精灵有两套不兼容参数即拒收。
FALLBACK={}
def load_fallback(db):
    sizes=dict(db.execute('select id,args_num from effect_info'))
    rows=db.execute('select id,side_effect,side_effect_arg from moves where id in (38392,29102)')
    table={}
    for mid,effects,args in rows:
        ids=json.loads(effects)
        data=json.loads(args)
        if not isinstance(ids,list) or not isinstance(data,list) or ids.count(2320)!=1:continue
        if any(type(sizes.get(i)) is not int for i in ids):continue
        if sum(sizes[i] for i in ids)!=len(data) or sizes[2320]!=8:continue
        off=sum(sizes[i] for i in ids[:ids.index(2320)])
        d=data[off:off+8]
        if not all(type(v) is int for v in d) or not 0<d[-1]<=50:continue
        key=({38392:4903,29102:3516}[mid],tuple(d[1:7]))
        table[key]=d[-1]
    FALLBACK.clear()
    FALLBACK.update(table)


def read(current,state,notes):
    for side,name in zip(SIDES,('我方','对方')):
        raw=current[side].get('buffs')
        
        if side=='player' and isinstance(raw,list):
            state[side]['mistike_ban']=any(
                isinstance(b,dict) and (b.get('id'),b.get('sp_type'),b.get('source_type'),b.get('source_id'))==(4297,1,2,2)
                and type(b.get('num')) is int and b['num']>0 for b in raw)
        if raw is None:continue   # 没发不等于空清单
        if not isinstance(raw,list):
            notes.append(name+'效果清单不全')
            continue
        observed={}
        uncertain=set()
        for b in raw:
            if not isinstance(b,dict) or any(type(b.get(k)) is not int for k in
                    ('id','num','sp_type','source_type','source_id')):
                notes.append(name+'效果清单不全')
                break
            i,n,d=b['id'],b['num'],b.get('data')
            key=b['sp_type'],b['source_type'],b['source_id']
            other=state[SIDES[1-SIDES.index(side)]]['pet_id']
            pair=live_effect(i,key,n,d,b,state[side]['pet_id'],other)
            if i in (2536,3384) and not any(isinstance(v,dict) and v.get('id')==62 and
                    type(v.get('lv')) is int and 0<n<=v['lv'] for v in current[side].get('signs') or []):
                pair=None
            if pair is not None and i not in observed:
                if n or i in PASSIVE or i==4464:observed[i]=pair
                continue
            if (i not in GROUPS.get(key,()) or not 0<=n<10000 or
                    not isinstance(d,list) or not d or any(type(v) is not int for v in d)
                    or i in SCALED and (len(d)<2 or not 0<d[1]<=1000)
                    or i in (3004,3005) and state[side]['pet_id']!=3577):
                uncertain.add(i)
                notes.append(f'{name}效果 #{i} 来源{key} 剩{n} 未校正')
                continue
            if n:
                observed[i]=(n,d[1] if i in SCALED else None)
        else:
            # 晨曦四图同时出现才足以还原缺穿戴局。缺项不能据此激活套装。
            chenxi={2328,2329,2330,2331}
            if chenxi & observed.keys() and not chenxi <= observed.keys()-uncertain:
                for i in sorted(chenxi & observed.keys()-uncertain):
                    uncertain.add(i)
                    notes.append(f'{name}效果 #{i} 来源(3, 2, 1) 剩0 未校正')
            p=state[side]
            p['buffs']={str(i):v for i,v in observed.items() if i not in uncertain}
            p['unmapped']=sorted(uncertain)
            for i,(n,_) in p['buffs'].items():
                if int(i) in (2328,2329,2330,2331):
                    notes.append(f'{name}效果 #{i} 晨曦套装')
                elif int(i) in PASSIVE:
                    notes.append(f'{name}效果 #{i} 常驻已算')
                elif int(i)==4464:
                    notes.append(f'{name}效果 #{i} 本次在场增伤{observed[4464][1]}%')
                else:
                    notes.append(f'{name}效果 #{i} 剩{n}'+('次' if int(i) in GROUPS[2,1,1] or int(i) in COUNTED else '回合'))


def restrictions(state):
    own,foe=(state[s] for s in SIDES)
    if not own['hp']:return [],set()
    a={int(k) for k in own.get('buffs',{})}
    b={int(k) for k in foe.get('buffs',{})} if foe['hp'] else set()
    hints=[]
    if 163 in a:
        hints.append(f"我方被封回血，剩 {own['buffs']['163'][0]} 回合")
    block=set()
    def add(reason,kind):
        hints.append(reason)
        block.add(kind)
    if CONTROL & {s['id'] for s in own.get('statuses',[]) if s['turns']>0}:add('被控住，放不出技能','stuck')
    if 4585 in a:add('属性技能被封','attr')
    if 4586 in a:add('攻击技能被封','attack')
    if 820 in a:add('攻击技能被封','attack')
    if 85 in b or 425 in b:add('属性技能被封','attr')
    if 784 in a:add('属性技能命中效果失效','attr_hit')
    mine,theirs=set(own.get('unmapped',[])),set(foe.get('unmapped',[])) if foe['hp'] else set()
    if 750 in a:add('我方攻击技能本回合没用','dead')

    if 841 in b:hints.append('对方下次挨打会回血')
    if b & {116,743,801,875,4515,4350}:
        hints.append('对方免疫下次攻击')
        if 875 in b:block.add('hard_armor')
        elif not ({914,4108} & mine or 694 in a):block.add('armor')
    if 749 in a:hints.append(f"使用属性技后，接下来 {own['buffs']['749'][1]} 回合攻击没用")
    if b & {3933,3203,4549}:hints.append('对方这回合伤害翻倍')
    if foe['hp'] and foe.get('immune'):hints.append('对方免疫控制和降能力')
    if 570 in a:add('攻击技能命中效果失效','attack_hit')
    if 829 in a or 827 in b:add('无法主动换人','switch')
    if 582 in b:
        add('攻击技能被封','attack')
        # 次数封攻下，未造成攻击伤害的 2430 仍能断回合并尝试空定。
        if not a & {820,4586} and 332 not in b:block.add('charge_seal')
    if b & {800,813,822} and not b & {116,801,875,4515,4350}:
        hints.append('对方免疫攻击')
        if not ({914,4108} & set(own.get('unmapped',[]))):block.add('armor')
    if 582 in a:hints.append('对方攻击技能被封')
    if 3004 in a or 85 in a or 425 in a:hints.append('对方属性技能被封')
    if 3004 in b:hints.append('魂印可能封属')  # 认不出前一回合目标槽，不能套给新登场者
    # 3425 的 37198 按公开必带处理。补位推演不能提前把假定的对手当作在场。
    passive=(foe['hp']>0 and not foe.get('incoming') and
             (foe['pet_id']==3425 or (foe['pet_id']==4676 and own.get('mistike_ban'))))
    if passive:
        add('对方在场，属性技无效','attr')
    elif 2811 in foe.get('unmapped',[]) and foe['hp'] and not foe.get('incoming'):hints.append('可能封属')
    if 2534 in a or 352 in a or 292 in b or 899 in b:block.add('attr')
    if 861 in b or a & {781,782}:block.add('attr_hit')
    if 332 in b:block.add('attack')
    if 860 in a:block.add('dead')
    if 712 in a:hints.append('攻击后可能封属')
    # 对方补位、先手断回合都可能撤掉挂在我方的回合效果。
    if foe.get('incoming') or not foe['hp'] or 4462 in b or 4462 in theirs:
        block.difference_update(('attr_hit','attack_hit','attack'))
    return list(dict.fromkeys(hints))[:2],block


def guard(state,opts,legal,moves):
    _,block=restrictions(state)
    if not block:return legal
    safe=legal.copy()
    for j,o in enumerate(opts):
        if not legal[0,j]:continue
        if o['action_type']=='switch':
            safe[0,j]='switch' not in block
            continue
        if o['action_type']=='skill' and 'stuck' in block:
            safe[0,j]=False
            continue
        meta=moves.get(o.get('skill_id'))
        if not meta:continue
        category,pierce,force,compensate=meta
        if force:continue
        if category==4:
            invalid='attr_hit' in block or ('attr' in block and not compensate)
        elif category in (1,2) and ('dead' in block or 'hard_armor' in block and not compensate):
            invalid=True
        elif category in (1,2):
            # 699 能穿盔，不能解除自身 820。发动后才断回合的技能不能倒过来解封。
            invalid=('attack_hit' in block or not compensate and
                     (('attack' in block and not ('charge_seal' in block and o.get('skill_id') in NO_RED))
                      or ('armor' in block and not pierce)))
        else:continue
        if invalid:safe[0,j]=False
    return safe if safe.any() else legal
