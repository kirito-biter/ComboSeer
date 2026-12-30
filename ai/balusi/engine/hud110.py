"""小窗唯一文案与出招保护。只读 84 原表、发布库、真服可见状态和已有识别结果。"""
import csv
import json
import re
from pathlib import Path
from html import escape
from functools import lru_cache
import buffs85
from signs85 import STAR_STATUS

def rows(name):
    with (Path(__file__).parent/'tables'/(name+'.csv')).open(encoding='utf-8-sig',newline='') as f:
        return list(csv.reader(f))[1:]

BUFF={int(r[0]):r[1:] for r in rows('buffs')}
SIGN={int(r[0]):r[1:] for r in rows('marks')}
STATUS={int(i):s for k,i,s,*_ in rows('status') if k=='异常状态'}
LEVEL=[s for k,i,s,*_ in rows('status') if k=='能力']
KINDS={'buffs':'效果','marks':'印记','signs':'印记','imprints':'印记','statuses':'异常'}
SIDES={'player':'你','enemy':'对方'}
SCOPE={'player':'你身上','enemy':'对方身上'}
def person(s,side):
    mine,other=('你','对方') if side=='player' else ('对方','你')
    return re.sub('自身|自己|己方|对手|对方',lambda m:other if m[0] in ('对手','对方') else mine,s)

def catalog(db):
    global elements,items,moves,terms,caps
    caps=dict(db.execute("select id,max_pp from moves"))
    elements=dict(db.execute('select id,cn from skill_types'))
    items={k:(hp,pp,clear,down) for k,hp,pp,clear,down in db.execute(
        'select item_id,hp,pp,remove_all_mon_stat,remove_bt_lv_down from battle_items')}
    terms={i:(n,txt or '') for i,n,txt in db.execute('select id,args_num,info from effect_info')}
    moves={k:(cat,power,info or '',raw,args) for k,cat,power,info,raw,args in db.execute(
        'select id,category,power,info,side_effect,side_effect_arg from moves')}

@lru_cache(None)
def effects(mid):
    if mid not in moves:return []
    try:
        ids,args=(json.loads(s or '[]') for s in moves[mid][-2:])
        result=[]
        for k in ids:
            count,txt=terms[k]
            if len(args)<count:break
            result.append((k,txt,args[:count]))
            args=args[count:]
        return result
    except (ValueError,KeyError,TypeError):return []

def arg819(history,side,data):
    # 图标没带第八项。只取同一方最近一次施放、六项能力完全匹配的官方 2320。
    for rec in reversed(history):
        for a in rec.get('actions',[]):
            if a.get('side')!=side:continue
            for k,_,args in effects(a.get('skill_id')):
                if k==2320 and len(args)==8 and args[1:7]==data[1:7] and args[0]>=data[0]:
                    return args[7]

def translate(b,side,history):
    i=b['id']; data=list(b.get('data') or [])
    if i not in BUFF:return '未收录','官方表缺此效果，原值 '+str(data),False
    label,txt=BUFF[i]
    if i==819 and len(data)==7:
        num=arg819(history,side,data)
        if num is not None:data.append(num)
    def fmt(m):
        kind=m[1];pos=int(m[2]);val=data[pos]
        if kind=='abst':return STATUS[val]
        if kind=='elem':return elements[val]
        if kind=='roundType':return f'{val} 回合内'
        if kind=='roundnext':return f'下 {val} 回合'
        if kind=='btlvAll':
            if len(data)<pos+6:raise IndexError
            return '、'.join(k+format(n,'+d') for k,n in zip(LEVEL,data[pos:]) if n)
        if kind:raise KeyError
        return str(val)
    try:txt=re.sub(r'{([a-zA-Z]*)\[?(\d+)\]?}',fmt,txt)
    except (KeyError,IndexError,TypeError):return label,'参数不全，原值 '+str(data)+'。'+txt,False
    if i==154:
        txt=f'{data[0]} 回合内对手用攻击技能，{data[1]}% 让对手{STATUS[data[2]]}'
    # 4297/2534 是挂在被限方的施法者视角。保留官方句子，单独注明位置。
    if i not in (4297,2534):txt=person(txt,side)
    return label,txt,'{' not in txt and bool(txt)

def mark(v,side):
    i=v['id'];lv=v.get('lv',v.get('num',v.get('layers')))
    if i not in SIGN:return '未收录','官方表缺此印记，层数 '+str(lv),False
    label,_,_,base,levels=SIGN[i]
    parts=dict(x.split('_',1) for x in levels.split(' | ') if '_' in x)
    detail=parts.get(str(lv),'')
    if i==226:
        # effect_icon 2567. The team's marker alone does not establish active immunity.
        if detail:
            return label,f"{SCOPE[side]}的神魂之器记录了{detail}。该方圣光灵神SP为神灵系时，免疫这些效果。",True
        return label,f"{SCOPE[side]}有神魂之器印记 #226，当前记录的效果不明。",False
    # 官方表的同一句不显示两次。层数、特殊值另外如实列在名称旁。
    s='。'.join(dict.fromkeys(x for x in (base,detail) if x))
    if not s and levels:s=levels
    return label,person(s.replace('\\n','\n'),side),bool(s) and '{' not in s

def rank(kind,i,side,text):
    if kind=='buffs':
        if i in (2328,2329,2330,2017,2003,3018):return 9
        if i==154 and side=='enemy':return 0
        if i in (749,841,4590,340,580,440,379,243,712,4200,802,116,875,4515,292):return 1
        if i in (750,570,781,352,782,784,820,332,861,4297,2534,899,860):return 2
    if re.search('无效|免疫|先制|无法|清空|反弹|失效|秒杀|闪避|反伤|异常|翻倍|吸取|恢复|下场|重生|反转|疲惫|麻痹|睡眠|击败',text):return 3
    if re.search('伤害|提升|减少|增加|威力|等级',text):return 9
    return 5

def inventory(rt,current,state,history):
    rows=[]
    for side in SIDES:
        p=current.get(side) or {}; parsed=state.get(side,{})
        signs={v['id'] for v in p.get('signs',[]) if isinstance(v,dict) and 'id' in v}
        for kind in KINDS:
            for v in p.get(kind) or []:
                if not isinstance(v,dict) or 'id' not in v:continue
                i=v['id'];why=''
                if kind=='buffs':
                    name,text,ok=translate(v,side,history)
                    if str(i) not in parsed.get('buffs',{}) and not (i==289 and 'round_drain' in parsed):
                        why='该来源或参数未同步到模拟器'
                elif kind=='statuses':
                    name=STATUS.get(i,'未收录');ok=i in STATUS;text=name+'，剩 '+str(v.get('turns'))+' 回合'
                    if not any(x['id']==i for x in parsed.get('statuses',[])):why='异常状态没有进入模拟器'
                else:
                    if kind=='marks' and i in signs:continue
                    name,text,ok=mark(v,side)
                    if kind!='signs' or not (rt.binding(v,p.get('pet_id')) or i==62 and parsed.get('immune')):
                        why='只有阶段印记，未同步' if kind=='marks' else '没有对应的印记规则或持有者不符'
                if not ok:
                    why='缺官方原文或参数'
                    text=f"{SCOPE[side]}有{KINDS[kind]} #{i}，暂时无法确认具体效果。"
                elif why and kind!='statuses' and not re.search(r'你|对方|自身|己方|对手|敌方|该|对面',text):
                    text=f"{SCOPE[side]}的{KINDS[kind]} #{i} 显示为「{text}」。"
                item=dict(side=side,kind=kind,id=i,name=name,text=text,why=why,ok=ok,
                          value={k:v[k] for k in ('num','extra','data','lv','turns','sp','layers') if k in v})
                if item not in rows:rows.append(item)
    return rows

def active(p):
    return {b['id'] for b in p.get('buffs',[]) if (b.get('num') or 0)>0 or b.get('sp_type')==3}

def flags(current,state):
    me,foe=(current[s] for s in SIDES)
    a,b=active(me),active(foe)
    signs={v['id'] for v in foe.get('signs',[]) if v.get('lv')}
    base=set(buffs85.restrictions(state)[1])
    if a & {352,4297,2534} or b & {292,899}:base.add('attr')
    if a & {782,781} or 861 in b:base.add('attr_hit')
    if 332 in b:base.add('attack')
    if a & {570,750}:base.add('dead')
    if b & {116,801,875,4515} and not a & {914,4108}:base.add('armor')
    if 195 in signs:base.discard('armor')
    if b & {6,58,274,347,398,641,2536,3019,4630} or signs & {33,62}:base.add('immune')
    if a & {810,163} or 4605 in b:base.add('heal')
    if 860 in a:base.add('nodamage')
    return base

def reason(rt,o,blocked):
    if 'to_pet_id' in o:return '不能主动换人' if 'switch' in blocked else ''
    mid=o.get('skill_id')
    if not mid:return ''
    if 'stuck' in blocked:return '被控住，放不出技能'
    if mid not in rt.buff_moves:return ''
    cat,pierce,force,benefit=rt.buff_moves[mid]
    if cat in (1,2) and 'dead' in blocked:return '攻击打不出伤害，命中效果也失效'
    if force:return ''
    if cat==4:
        if 'attr_hit' in blocked or ('attr' in blocked and not benefit):return '属性技被封'
        lines=effects(mid)
        if len(lines)==1:
            text=lines[0][1]
            if 'immune' in blocked and re.fullmatch(r'(?:命中则)?(?:\{0\}%|100%)?(?:概率)?(?:使|令)对手(?:\{\d\}|麻痹|睡眠|疲惫|害怕)',text):return '唯一效果被对方免疫'
            if 'heal' in blocked and re.fullmatch(r'恢复自身(?:最大体力的1/\{0\}|\{0\}点体力)',text):return '只能回血，已被封'
    elif cat in (1,2):
        if not benefit and 'attack' in blocked and not ('charge_seal' in blocked and mid in buffs85.NO_RED):
            return '攻击技被封'
        if not benefit and ('hard_armor' in blocked or not pierce and 'armor' in blocked):return '对方免疫攻击'
        if 'nodamage' in blocked and not effects(mid):return '只能造成伤害，已被封'
    return ''

def filter_actions(rt,legal,current,state):
    blocked=flags(current,state) if current['player']['hp'] else set()
    safe=[];excluded=[]
    for o in legal:
        msg=reason(rt,o,blocked)
        if msg:excluded.append(dict(o,reason=msg))
        else:safe.append(o)
    return safe,excluded,blocked

def warnings(current,state,left,blocked):
    me,foe=(current[s] for s in SIDES)
    if not me['hp']:return ['对方免疫控制和降能力'] if state['enemy'].get('immune') else []
    a,b=active(me),active(foe)
    hints=[]
    public=state['enemy'].get('buffs',{})
    if '4585' in public:hints.append('对方属性技被封')
    if '4586' in public:hints.append('对方攻击技被封')
    if '743' in state['player'].get('buffs',{}):hints.append('你免疫下次攻击')
    if 'stuck' in blocked:hints.append('你被控住了，放不出技能')
    else:
        if blocked & {'attr','attr_hit'}:hints.append('你的属性技命中效果失效' if 'attr_hit' in blocked else '你的属性技被封')
        if 'dead' in blocked:hints.append('攻击技打不出伤害，命中效果也失效')
        elif 'attack' in blocked:hints.append('你的攻击技被封')
        elif 'nodamage' in blocked:hints.append('你打不出伤害，也不能附加异常')
        elif 781 in a:hints.append('你的技能命中效果失效')
    for v in foe.get('buffs',[]):
        if v['id']==154 and '154' in state['enemy'].get('buffs',{}) and 154 in b:
            hints.append(translate(v,'enemy',[])[1])
            break
    if 749 in a and '749' in state['player'].get('buffs',{}):
        hints.append(f"用属性技后，接下来 {state['player']['buffs']['749'][1]} 回合攻击无效")
    if 'heal' in blocked:hints.append('你的回血效果被封' if 4605 in b else '你不能靠技能回血')
    if 'switch' in blocked:hints.append('你不能主动换人')
    if 'immune' in blocked:hints.append('对方免控，还会反弹异常' if 58 in b else '对方免控')
    if 'armor' in blocked:hints.append('对方免疫攻击' if b & {813,822,4515} else '对方免疫下次攻击')
    if 841 in b:hints.append('对方下次挨打会回血')
    if b & {108,208,3933,3203,4549,4058,4627} or any(x['id']==353 and x.get('data',[None])[-1]==100 for x in foe.get('buffs',[])):
        hints.append('对方攻击伤害翻倍')
    hints.append(' · '.join(f'{name} {left[item]}' for item,name in buffs85.RESCUE.items()))
    return hints[:3]

def empty_item(a,me):
    """复合药每一项都明确无用才拿掉。未上报和零值分开。"""
    hp,pp,clear,down=items.get(a.get('item_id'),(None,)*4)
    if not any((hp,pp,clear,down)):return False
    if hp and me['hp']!=me.get('max_hp'):return False
    if clear and me.get('statuses')!=[]:return False
    if down:
        levels=me.get('stages',{})
        if len(levels)!=6 or min(levels.values())<0:return False
    if pp:
        skills=me.get('skills')
        if not skills or any(caps.get(h['id']) is None or h['pp']<caps[h['id']] for h in skills):return False
    return True


def comeback(a,state,blocks,history):
    """只用当前公开效果和这对精灵已打出的非暴击红伤，不试走下一回合。"""
    me,foe=state['player'],state['enemy']
    weakened=any(v<0 for v in me.get('stages',{}).values())
    if 'item_id' in a:
        hp,_,clear,down=items[a['item_id']]
        if clear and 'stuck' in blocks or down and weakened:return 5
        return int(bool(hp and me['hp']<me.get('max_hp',me['hp'])))
    if 'to_pet_id' in a:return 5 if blocks & {'stuck','attack','attr','attr_hit','dead'} else 1
    mid=a['skill_id']
    cat,power,*_=moves[mid]
    lines=effects(mid)
    attack=cat in (1,2) and not blocks & {'attack','dead','nodamage','hard_armor'}
    if attack and ('armor' not in blocks or any(k==699 for k,_,_ in lines)) and foe['hp']:
        need=foe['hp']+foe.get('shield',0)+foe.get('const_shield',0)
        for rec in reversed(history):
            if any(rec.get('state',{}).get(s,{}).get('pet_id')!=state[s]['pet_id'] for s in SIDES):continue
            if not any(x.get('side')=='player' and x.get('skill_id')==mid and not x.get('not_executed')
                       for x in rec.get('actions',[])):continue
            hit=next((x for x in rec.get('results') or [] if x.get('side')=='player'),{})
            if not hit.get('crit') and (hit.get('hurt') or 0)>=need:return 7
            break
    for code,text,args in lines:
        if blocks & {'attack','attr','attr_hit','switch','armor'} and text.startswith(('消除对手回合类效果','消除双方回合类效果')):return 5
        if weakened and text.startswith(('解除自身能力下降','反转自身能力下降')):return 5
        if code in (46,570,688,816,1288,1293) or code==972 and me['hp']<foe['hp']:return 6
        if code in (1265,1300) or code==191 and 'immune' not in blocks:return 4
    return 3 if attack and power else 2


def shortlist(result,state,blocks,history):
    raw=result['raw_policy']
    useful=[a for a in raw if a['action_type']!='pass' and not empty_item(a,state['player'])]
    # 多选回合首二差的实战中位数约 20 个百分点。空过必须领先原始第二名。
    if raw[0]['action_type']=='pass' and (len(raw)==1 or raw[0]['confidence']-raw[1]['confidence']>=.20):
        useful.insert(0,raw[0])
    if not useful:useful=[a for a in raw if a['action_type']=='pass']
    # 按全部合法动作的均匀概率衡量偏差，避免头两名相近但尾部极低也重排。
    if len(raw)>1 and all(abs(a['confidence']*len(raw)-1)<=.20 for a in raw):
        useful.sort(key=lambda a:comeback(a,state,blocks,history) if a['action_type']!='pass' else 0,reverse=True)
    if useful:result['top']=[a.copy() for a in useful[:3]]


def consequence(a,current,blocked):
    kind=a['action_type']
    if kind=='switch':
        target=next((p for p in current['player'].get('bench_hp',[]) if p['pet_id']==a['to_pet_id']),None)
        return f"当前体力 {target['hp']}" if target else '让后备上场'
    if kind=='pass':return '这回合不出手'
    if kind=='item':
        hp,pp,clear,down=items[a['item_id']]
        return '，'.join(s for s in ('解除异常' if clear else '解弱化' if down else '',
                       f'最多回 {hp} 体力' if hp else f'次数+{pp}' if pp else '') if s) or '消耗一瓶药'
    mid=a['skill_id'];cat,power,info,_,_=moves[mid]
    lines=effects(mid)
    if 'charge_seal' in blocked and mid in buffs85.NO_RED:return '没有红伤仍可断回合、尝试空定'
    if cat in (1,2) and 841 in active(current['enemy']):return '攻击伤害会给对方回血'
    for code,txt,args in lines:
        if code==699 and 'armor' in blocked:return '能穿过对方的攻击免疫'
        if code==2404 and current['enemy'].get('max_hp') and current['enemy']['hp']*100>current['enemy']['max_hp']*args[0]:
            return f'对方体力高，威力 +{args[1]}%'
        if code==954 and current['player']['hp']<current['enemy']['hp']:return '你体力较低，先制 +1'
        if code==2422:return '护盾值也计入攻击'
        if code==2459:return '交换低于对方的能力等级'
        if code==760:return '攻击不会被克制关系削弱'
        if code==769 and current['enemy'].get('statuses')==[]:return f'对方无异常，伤害 +{args[0]}%'
        if code==1979:return '耗尽体力，清除对方回合效果'
        if code==1283:return f'全属性 +{args[0]}，先出手时强化翻倍'
        if code==191:return f'反弹异常 {args[0]} 回合'
        if code in (736,879,891,928):return '消除对方能力提升' if code==736 else '吸取对方能力提升' if code==891 else '消除对方回合效果'
        if txt.startswith('全属性+{0}') and args:return '全属性 +'+str(args[0])
        if code==2236:return f'下 {args[0]} 次可翻倍的支援翻倍'
    for code,txt,args in lines:
        if txt.startswith('消除对手回合类效果'):return '消除对方回合效果'
        if txt.startswith('消除对手能力提升'):return '消除对方强化'
        if txt.startswith('吸取对手能力提升'):return '吸取对方强化'
        if txt.startswith('反转自身能力下降'):return '把你的弱化变成强化'
        if txt.startswith('反转对手能力提升'):return '把对方强化变成弱化'
        if txt.startswith('解除自身能力下降'):return '解除你的弱化'
        if code==1139:return '消除双方回合效果'
        if code==922:return f'{args[0]} 回合末解除并反弹弱化'
        if code==1440:return f'免疫下 {args[0]} 次异常'
        if code==1935:return f'反弹下 {args[0]} 次异常'
        if code==699:return '无视攻击免疫'
        if code==2094:return f'每篇空妄诗章增伤 {args[0]}%'
        if code==971:return f'用技能吸取对方体力上限的 1/{args[1]}'
    if cat in (1,2):return ('物理' if cat==1 else '特殊')+'攻击，威力 '+str(power) if power else '造成攻击伤害'
    for s in re.split('[；。]',info):
        if not s or '！' in s or 'immune' in blocked and '对手' in s:continue
        if len(s)<=22:return person(s.rstrip('了'),'player')
    return '使用属性技能，不直接攻击'

def inflicts(mid,status):
    # 效果模板里的异常参数是从 0 开始的编号，印记 lv 从 1 开始。
    # 匹配施加对象，避开“对手处于麻痹时”之类的条件及回合数、六项能力参数。
    clauses=[moves[mid][2]]
    for code,text,args in effects(mid):
        if code==2320:continue  # 六项能力变化
        clauses.append(text)
        for match in re.finditer(r'(?:对手|对方|目标|令其|使其)(\{\d+\}(?:、\{\d+\})*)(?=$|[，。；,]|\{\d+\}回合)',text):
            for index in re.findall(r'\d+',match[1]):
                if int(index)<len(args) and STATUS.get(args[int(index)])==status:
                    return True
    for text in clauses:
        if re.search(r'(?:令|使|让|将)(?:对手|对方|目标|其)(?:陷入|进入|附加)?'+status,text):
            return True
        if re.search(r'随机附加[^，。；]*'+status,text):return True
    return False


def star_warning(result,enemy):
    # 只装饰已完成排序的三张卡，不能改动 legal 或用于推演的状态。
    for mark in enemy.get('signs',[]):
        if mark.get('id')!=94 or mark.get('engine_mark'):continue
        name=STAR_STATUS.get(mark.get('lv'))
        if not name:continue
        warning=f'对方会把{name}变成星赐，{name}控不住他'
        result['hints']=[warning,*result['hints']][:3]
        result['notice']=' · '.join(filter(None,(warning,result['notice'])))
        for a in result['top']:
            if a.get('skill_id') in moves and inflicts(a['skill_id'],name):
                a['effect']='控不住 · '+a['effect']
        break


def decorate(result,entries,current,state,left,blocked,excluded):
    # equipment() 的两侧公开说明中，未识别、缺失和明确未学三种情况分开。
    result['wear']=[]
    for info in result['gear']:
        suit=re.match(r'^(我方|对方)套装 (.+?)（未建模），',info)
        if suit:result['wear'].append(suit[1]+'套装没学过 · '+suit[2].removesuffix('套装'))
    for a in result['top']:a['effect']=consequence(a,current,blocked)
    hints=warnings(current,state,left,blocked)
    unique={}
    for v in entries:
        if v['why']:
            score=rank(v['kind'],v['id'],v['side'],v['text'])
            if v['text'] not in hints:unique.setdefault((v['side'],v['text']),(score,v))
    ordered=[x for _,x in sorted(unique.values(),key=lambda p:p[0])]
    if ordered and rank(ordered[0]['kind'],ordered[0]['id'],ordered[0]['side'],ordered[0]['text'])>=9:ordered=[]
    result.update(hints=hints,unscored=ordered,excluded=excluded)
    result['notice']=' · '.join(hints+([SCOPE[ordered[0]['side']]+' · 这条没算进建议　'+ordered[0]['text']] if ordered else []))

def timeline(folder,rows):
    # 同回合先补位再选招，保留两种建议与当时那一帧的原文。
    turns={}
    for r in rows:
        t=r['turn'];k=r['kind']
        if k=='advice' and r.get('phase') not in ('fight','replace'):continue
        if k not in ('advice','scene','settle','receipt'):continue
        piece=turns.setdefault(t,{'picks':{},'facts':{},'effects':{},'excluded':{}})
        if k=='scene':
            for x in r['entries']:
                piece['effects'][x['side'],x['kind'],x['id'],str(x['value']),x['text'],x['why']]=x
        if k=='advice':
            if r.get('uncertain'):piece['risk']=r['uncertain']
            piece['picks'][r['phase']]='、'.join(x['label'] for x in r['top'])
            for a in r.get('excluded',[]):piece['excluded'][a['action']]=a['reason']
        if k=='receipt' or k=='settle' and not piece['facts']:piece['facts']=r
    out=['<section style="display:block"><h2>逐回合复盘</h2>']
    for t,b in turns.items():
        f=b['facts'];labels=f.get('labels','没有收到结算')
        click=f.get('clicked_label') or '未读到点击'
        hp='　'.join(SIDES[s]+'剩 '+str(p['hp'])+' 体力' for s,p in f.get('observed',{}).items() if 'hp' in p)
        picks='　'.join(('补位 ' if s=='replace' else '出招 ')+v for s,v in b['picks'].items()) or '本回合未出建议'
        out.append(f'<div class="turn" id="r{t}"><h3>第 {t} 回合</h3><b>建议　{escape(picks)}</b><br>你点了　{escape(click)}<br>实际　{escape(labels)}　{escape(hp)}')
        if b.get('risk'):out.append('<p>这回合把握低　'+escape(b['risk'])+'</p>')
        if f.get('replaced'):out.append('<br>实际补位　'+escape(f['replaced']))
        if b['excluded']:out.append('<p>已拦下　'+escape('；'.join(a+' · '+why for a,why in b['excluded'].items()))+'</p>')
        rest=list(b['effects'].values())
        for skipped in (True,False):
            out.append('<h4>'+('没算进建议' if skipped else '已同步的实况')+'</h4>')
            group=[x for x in rest if bool(x['why'])==skipped]
            if not group:out.append('无记录')
            for v in group:
                value=v['value'];suffix=''
                if v['kind']!='buffs':
                    for key,unit in (('lv','层'),('layers','层'),('num','层'),('sp','特殊值'),('turns','回合')):
                        if value.get(key):suffix+=' '+(unit+str(value[key]) if key=='sp' else str(value[key])+unit)
                head=f"{SCOPE[v['side']]} · {KINDS[v['kind']]} #{v['id']} {v['name']}{suffix}"
                reason='　这条没算进建议 · '+v['why'] if skipped else ''
                out.append('<p class="observed"><b>'+escape(head)+'</b>　'+escape(v['text'])+'<br><small>'+escape(reason)+'</small></p>')
        out.append('</div>')
    out.append('</section>')
    return ''.join(out)

@lru_cache(None)
def threshold():
    return json.loads((Path(__file__).parent/'tables/threshold.json').read_text())['hp']

def miss(pred,truth):
    errors=[]
    control=False
    for k in SIDES:
        actual=truth[k];before=pred.get(k,{})
        if actual.get('pet_id')!=before.get('pet_id') or not {'hp'}<=before.keys():continue
        if bool(actual['hp'])!=bool(before['hp']):
            return '上回合把'+('你的精灵' if k=='player' else '对方')+('误判为倒下' if actual['hp'] else '误判为存活')
        errors.append(abs(actual['hp']-before['hp']))
        if k=='enemy' and actual['hp'] and 'statuses' in actual:
            def controlled(v):return any(x['id'] in buffs85.CONTROL and x['turns']>0 for x in v.get('statuses',[]))
            control=controlled(before) and not controlled(actual)
    if control:return '上回合预计能控住对方，实际没控住'
    if errors and max(errors)>=threshold():return f'上回合血量算偏了 {max(errors)}'
    return ''

def risk(result,previous,current):
    if previous:return previous
    for v in result.get('unscored',[]):
        # 只看当回合仍未计入的公开项。来源不明的触发概率不当成必然。
        # 常驻的小额数值加成单独留在复盘。
        i=v['id'];mine=v['side']=='player'
        owner='你' if mine else '对方'
        if v['kind']=='buffs':
            if i in {123,2151}:return owner+'的攻击可能秒杀，建议没算进去'
            if i in {4508,4513,4623}:return owner+'的先制变化没算进建议'
            if i in {12,4625}:return owner+'会回血，建议没算进去'
            if i==697:return owner+'会吸取体力，建议没算进去'
            if i in {217,621,4626}:return owner+'的额外伤害没算进建议'
            if i==279:return owner+'的反伤没算进建议'
            if i in {538,4510}:return owner+'的减伤没算进建议'
            if i in {822,4515}:return owner+'的攻击免疫没算进建议'
            if i==2811:return ('对方' if mine else '你')+'的属性技可能失效，建议没算进去'
            if i in {243,580}:return owner+'的选招惩罚没算进建议'
            if mine and i in {749,750,570,781,782,784,820,860,352,4297,2534}:return '你的技能受限，建议没算全'
            if not mine and i in {116,801,841,875,4515,292,899,332,861,4590,243,154,340,440,379,580,712,419,230}:
                if i==841:return '对方挨打会回血，建议没算进去'
                if i in {116,801,875,4515,230}:return '对方会挡住攻击，建议没算进去'
                if i in {154,340,440,379,4590,580}:return '选招可能让你中异常，建议没算进去'
                return '对方会限制你的出招，建议没算全'
            if not mine and i in {108,208,3933,3203,4549,4058,4627}:return '对方攻击伤害翻倍，建议没算进去'
        if v['kind'] in ('signs','marks'):
            if i in {33,45,46,49,50,62,214}:return owner+'的免疫效果没算进建议'
            if i in {71,125}:return owner+'受击时的效果没算进建议'
    return ''
