"""Append one durable public decision or settlement at a time."""
import json
import hud110
import os
from collections import defaultdict
from datetime import datetime, timezone
from pathlib import Path

FIELDS=('hp','max_hp','hp_ratio','stages','statuses','signs','skills','bench_hp')
STATS=('atk','sp_atk','def','sp_def','spd','acc')


def save(root,bid,**data):
    append(root,bid,[data])

def append(root,bid,records):
    path=root/str(bid)
    path.mkdir(parents=True,exist_ok=True)
    now=datetime.now(timezone.utc).isoformat()
    with (path/'advisor.jsonl').open('a',encoding='utf-8') as f:
        for data in records:
            rec=dict(battle_id=bid,utc=now,**data)
            f.write(json.dumps(rec,ensure_ascii=False,allow_nan=False)+'\n')
        f.flush()
        os.fsync(f.fileno())


def flatten(s):
    for field in ('pet_id','hp','max_hp','hp_ratio'):
        if field in s:
            yield field,s[field]
    for k in STATS:
        if k in s.get('stages',{}):
            yield 'stages.'+k,s['stages'][k]
    for key,v in [('statuses','turns'),('signs','lv'),('skills','pp'),('bench_hp','hp')]:
        for item in s.get(key,[]):
            if v in item and (key!='bench_hp' or item['pet_id']!=s['pet_id']):
                prefix='engine_signs' if key=='signs' and item.get('engine_mark') else key
                yield f"{prefix}.{item.get('id',item.get('pet_id'))}.{v}",item[v]
                if key=='bench_hp' and 'max_hp' in item:
                    yield f"bench_hp.{item['pet_id']}.max_hp",item['max_hp']


def compare(pred,truth,causes):
    out=[]
    for side,s in truth.items():
        p=pred[side]
        left,right=dict(flatten(p)),dict(flatten(s))
        if 'hp_ratio' in s:
            left['hp_ratio']=p['hp']/p['max_hp']
        keys=set(right)
        for k in left:
            if k.split('.')[0] in ('statuses','signs') and k.split('.')[0] in s:
                keys.add(k)
        for k in sorted(keys):
            before=left.get(k)
            after=right.get(k)
            if before==after:
                continue
            delta=None if None in (before,after) else after-before
            if k=='hp_ratio' and abs(delta)<=.02:
                continue
            out.append(dict(side=side,pet_id=s['pet_id'],field=k,engine=before,observed=after,
                            delta=delta,candidates=causes))
    return out


def read(folder):
    with (folder/'advisor.jsonl').open(encoding='utf-8') as f:
        for line in f:
            if line.endswith('\n'):
                yield json.loads(line)


def first_panels(facts):
    # A first observed maximum is calibration data, not evidence of a damage rule.
    seen=set()
    for t,r in sorted(facts.items()):
        foe=r['observed']['enemy']['pet_id']
        if foe not in seen and r['actions'].get('enemy',{}).get('to_pet_id')==foe:
            for d in r['diff']:
                if d['side']=='enemy' and d['field']=='max_hp':
                    yield t
        seen.add(foe)


def annotations(row):
    for text in row.get('gear',[]) if row['kind']=='start' else []:
        yield text
    yield from row.get('notes',[])
    if row['kind']=='gap':yield row['reason']
    if row['kind']=='correction':
        for d in row['diff']:
            side='我方' if d['side']=='player' else '对方'
            yield f"选招前 {side} #{d['pet_id']} {d['field']} · {d['engine']} → {d['observed']}"


def report(folders):
    details={}
    groups=defaultdict(list)
    mistakes=[]; changes=[]; gaps=[]; results=[]; panels=[]
    for folder in folders:
        picks={}; facts={}; winner=None
        for r in read(folder):
            t=r['turn']; bid=r['battle_id']
            for text in annotations(r):details[f'局 {bid} 第 {t} 回合 · {text}']=None
            if r['kind']=='advice' and r['phase']=='fight':
                picks[t]=r
            if r['kind']=='settle':
                facts[t]=r
            if r['kind']=='end':
                winner=r['winner']
            if r['kind']=='stop':
                gaps.append(f"局 {bid} 第 {t} 回合 · {r['reason']}")
        results.append(f"局 {folder.name} · {len(facts)} 回合已对照 · {winner or '未收到结算'}")
        initial=set(first_panels(facts))
        for t,r in facts.items():
            ref=f"局 {r['battle_id']} 第 {t} 回合"
            for d in r['diff']:
                effect=' / '.join(d['candidates']) or '未定位'
                if t in initial and d['side']=='enemy' and d['field'] in ('hp','max_hp'):
                    panels.append(f"{ref} · {r['labels']} · #{d['pet_id']} {d['field']}，种族基线 {d['engine']} → 实测 {d['observed']}")
                    continue
                who='我方' if d['side']=='player' else '对方'
                key=f"{who} #{d['pet_id']} {d['field']} · 候选 {effect}"
                change='' if d['delta'] is None else f"（实测减引擎 {d['delta']:+g}）"
                groups[key].append(f"{ref} · {d['engine']} → {d['observed']}{change} · {r['labels']}")
            if not r['clicked']:
                gaps.append(ref+' · 未读到点击')
            if t not in picks:
                continue
            p=picks[t]; top=p['top'][0]
            prior=p['win_prob']
            after=picks.get(t+1,{}).get('win_prob')
            if after is None and t==max(facts):
                after={'player':1,'enemy':0,'draw':.5}.get(winner)
            if prior>=.70 and r['lost']:
                mistakes.append(f"{ref} · 赢面 {prior:.0%} 仍掉宠")
            if after is not None and prior-after>=.20:
                mistakes.append(f"{ref} · 赢面 {prior:.0%} → {after:.0%}")
            if r['clicked'] and any(top.get(k)!=v for k,v in r['clicked'].items()):
                outcome='后续未知' if after is None else (
                    ('好转' if after>prior else '变差' if after<prior else '持平')+f' {prior:.1%} → {after:.1%}')
                changes.append(f"{ref} · 建议 {top['label']}，点击 {r['clicked_label']} · {outcome}")
    rule=[]
    for key,items in sorted(groups.items(),key=lambda x:-len(x[1])):
        rule.append(f"**{len(items)} 次** {key}\n"+'\n'.join('  - '+i for i in items))
    sections=[('实况校正与识别',list(details)),('规则差异 · 按次数',rule),('模型误判线索',mistakes),('实际点击和首选不同',changes),('首次登场 · 未知面板校正，不计规则错误',panels),('缺失或停荐',gaps)]
    lines=['# 这局学到什么' if len(results)==1 else '# 多局复盘','',*results,'',
           '效果只列排查候选。随机、隐藏面板、装备与识别误差也能造成偏差。详见同局 advisor.jsonl 中的动作、事件时点和校正前后值。',
           '赢面为价值网络的折算分，平局按半分。好转或变差按下一决策或终局衡量，无法证明换成首选会怎样。']
    for title,entries in sections:
        lines.extend(['','## '+title,'']+(['- '+entry for entry in entries] or ['无记录']))
    return '\n'.join(lines)+'\n'


def finish(folder):
    tmp=folder/'review.new'
    tmp.write_text(report([folder]),encoding='utf-8')
    tmp.replace(folder/'review.md')

    page=folder/'review.html.new'
    page.write_text(page_html(folder),encoding='utf-8')
    page.replace(folder/'review.html')


def page_html(folder):
    from html import escape
    picks={}; facts={}; winner=None; rounds=None
    notes={}
    for row in read(folder):
        n=row['turn']
        for text in annotations(row):notes[n,text]=None
        if row['kind']=='advice' and row['phase']=='fight':
            picks[n]=row
        if row['kind']=='settle':
            facts[n]=row
        if row['kind']=='end':
            winner=row['winner'];rounds=n
    if rounds is None:
        # Replays may end on a disconnect. Do not invent a result or a final round.
        rounds=max(facts.keys() | picks.keys(),default=0)
    initial=set(first_panels(facts))
    issues=[[],[],[]]
    clicked=agreed=0
    for t,f in sorted(facts.items()):
        if t in picks:
            p=picks[t]
            top=p['top'][0]
            v=p['win_prob']
            next_v=picks.get(t+1,{}).get('win_prob')
            if next_v is None and t==rounds:
                next_v={'player':1,'enemy':0,'draw':.5}.get(winner)
            trend=f'{v:.0%} → {next_v:.0%}' if next_v is not None else '后续未知'
            if f['clicked']:
                clicked+=1
                if all(top.get(k)==value for k,value in f['clicked'].items()):
                    agreed+=1
                else:
                    issues[0].append((t,f"它要{top['label']}，你点了{f['clicked_label']}"+('，掉了一只' if f['lost'] else ''),trend))
            if v>=.70 and f['lost']:
                issues[1].append((t,'高赢面掉宠 · '+f['labels'],trend))
            elif next_v is not None and v-next_v>=.20:
                issues[1].append((t,'赢面骤降 · '+f['labels'],trend))
        for d in f['diff']:
            if t in initial and d['side']=='enemy' and d['field'] in ('hp','max_hp'):
                continue
            side='我方' if d['side']=='player' else '对方'
            name={'hp':'体力','max_hp':'体力上限','hp_ratio':'血条比例'}.get(d['field'],d['field'])
            text=f"{side} #{d['pet_id']} {name} · 游戏 {d['observed']}，模拟器 {d['engine']} · {f['labels']}"
            issues[2].append((t,text,'差 '+format(d['delta'],'+g') if d['delta'] is not None else '有无不符'))
    palette=['#e5484d','#d98a00','#4f7cf0']
    labels=['你没听它的','它看走眼了','规则对不上']
    result={'player':'胜','enemy':'负','draw':'平'}.get(winner,'未结算')
    out=['''<!doctype html><html lang="zh"><meta charset="utf-8"><meta name="viewport" content="width=device-width">
<title>这局学到什么</title><style>
.turn{padding:12px 16px;margin-bottom:24px;background:#f5f8fc;border-radius:12px}.turn h3{color:#096558}.turn h4{margin:14px 0 4px}.turn .observed{color:#29384d;white-space:pre-wrap;word-wrap:break-word}.turn small{color:#87521e}body{overflow-x:hidden;margin:0;background:#f4f6fa;color:#17243b;font:16px/1.55 "Microsoft YaHei UI",sans-serif}
main{word-wrap:break-word;overflow-wrap:anywhere;max-width:820px;margin:24px auto;padding:24px;border-radius:18px;background:white}
header,article{display:flex;align-items:center;gap:14px}header{font-size:20px}
small,p{font-size:14px;color:#62718a}header small{margin-left:auto}
strong{background:#167857;color:white;border-radius:8px;padding:3px 12px}
article{padding:10px 0;border-bottom:1px solid #e3e8f0}article b{font-size:14px;white-space:nowrap}
article span{flex:1;min-width:0;word-break:break-all}article i{white-space:nowrap;font-style:normal;font-variant-numeric:tabular-nums}
svg{width:100%;margin:18px 0}summary{cursor:pointer;font-weight:bold;padding:10px 0}
details{border-top:1px solid #dde4ed}a{color:#27549a}circle:hover{r:7}
</style><main>''', f'<header><strong>{result}</strong>局 {folder.name}<small>{rounds} 回合　听了 {agreed} / {clicked} 次已知点击</small></header>']
    if picks:
        points=[]
        out.append('<svg viewBox="0 0 720 184"><path d="M12 80H708" stroke="#c4d1df" stroke-dasharray="4 4"/>')
        for t,p in sorted(picks.items()):
            x=12+696*(t-1)/max(1,rounds-1)
            y=150-p['win_prob']*140
            color=next((palette[i] for i,items in enumerate(issues) if any(k==t for k,_,_ in items)),'#168361')
            points.append((t,x,y,color))
        for left,right in zip(points,points[1:]):
            a,x,y,_=left; b,u,v,_=right
            if b!=a+1:
                continue
            out.append(f'<path d="M{x} 150V{y}L{u} {v}V150Z" fill="#1fae8020"/><path d="M{x} {y}L{u} {v}" stroke="#1fae80" stroke-width="2.5"/>')
        for t,x,y,c in points:
            out.append(f'<circle data-turn="{t}" cx="{x}" cy="{y}" r="4" fill="{c}"><title>第 {t} 回合 · {picks[t]["win_prob"]:.1%}</title></circle>')
            if t in (1,rounds) or t%5==0:
                out.append(f'<text x="{x}" y="172" text-anchor="middle" font-size="12">{t}</text>')
        out.append('</svg>')
    else:
        out.append('<p>本局没有完整决策帧，无法画出赢面。</p>')
    out.append(hud110.timeline(folder,read(folder)))
    for i,rows in enumerate(issues):
        out.append(f'<details open><summary style="color:{palette[i]}">{labels[i]} · {len(rows)}</summary>')
        for t,desc,value in rows:
            out.append(f'<article><b>第 {t} 回合</b><span>{escape(desc)}</span><i>{escape(value)}</i></article>')
        out.append('</details>')
    if notes:
        out.append('<details open><summary>实况校正与识别</summary>')
        for t,text in notes:out.append(f'<article><b>第 {t} 回合</b><span>{escape(text)}</span></article>')
        out.append('</details>')
    out.append('<p>赢面按下一次判断或终局折算，平局按半分。点击与结果的相关性不能证明换招会更好。规则差异还需排除隐藏面板、随机和识别误差。</p><a href="review.md">按频次排查</a>　<a href="advisor.jsonl">逐回合日志</a></main></html>')
    return ''.join(out)
