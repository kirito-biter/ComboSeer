"""新增列都在旧的 1488 列和本局限额表之间。D-1 仍专用于 BP。"""
import json
import re
import sqlite3
from functools import lru_cache
from pathlib import Path
from paths import ENGINE

OLD=1488
CLOCK=OLD
ACTION=CLOCK+90
KNOWN=ACTION+5*10
TOTAL=KNOWN+6*55
ROWS=TOTAL+2
WIDTH=14
LIMIT=48  
BOARD=ROWS+WIDTH*LIMIT
D=BOARD+19+1
# 引擎里没编号、或几种共用一个编号的印记，按名字给独立编号段，顺序只追加。
NAMES=['蚩庸之锁','蚀砚之泪','群辉加护','群芳加护','神话','消耗全部体力',
       '致命印记1','致命印记2','致命印记3','致命印记4','致命印记5','渐烬·无时点','渐烬·耗尽']
NAMED=60000
# 对局里冒出词表外的编号时落到这几行，各占一个专门编号，不与「没有」的 0 混。
UNKNOWN,UNKNOWN_MOVE,UNKNOWN_PET=59999,49999,9999
MOVED=300000000  # 一只精灵亮出第六个以后的招式，用效果行给出，来源写 MOVED+招式编号
PUBLIC=json.loads((Path(__file__).resolve().parent/'public21.json').read_text())

COMMENT=re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"',re.S)
NUMBER=re.compile(r"(?<![\w.])\d[\d']*(?![\w.])")
SUM=re.compile(r"(?<![\w.])[\w']+(?:\s*[*+]\s*[\w']+)+(?!\w)")
CONSTANT=re.compile(r"\b(?:constexpr|const)\s+(?:inline\s+|static\s+)*(?:int|auto|std::int32_t)\s+(\w+)\s*=\s*([\w\s+*'-]+);")
def evaluate(text,known):
    """只算整数的加减乘和已知常量，算不出返回 None。"""
    text=text.replace("'",'')
    value=None;op='+'
    total=0;product=None
    for token in re.findall(r'\w+|[-+*]',text):
        if token in '+-*':
            op=token
            continue
        value=int(token) if token.isdigit() else known.get(token)
        if value is None: return None
        if op=='*':
            if product is None: return None
            product*=value
        else:
            total+=product or 0
            product=-value if op=='-' else value
    return None if value is None else total+(product or 0)

@lru_cache(None)
def engine_scan():
    """引擎源码里写得出值的整数。只求宽，用来垫底；写不出值的由 collect32 实跑收进 ids.json。"""
    files={}
    for part in ('include','src','resources'):
        for path in sorted((ENGINE/part).rglob('*'),key=lambda p:p.relative_to(ENGINE).parts):
            if path.suffix in ('.cpp','.h'):
                files[path]=COMMENT.sub(' ',path.read_text())
    if not any(path.suffix=='.cpp' for path in files):
        raise RuntimeError(f'引擎源码不在 {ENGINE}，无法收集来源编号')
    shared={}
    def constants(text,known):
        waiting=CONSTANT.findall(text)
        while waiting:
            left=[]
            for name,expression in waiting:
                value=evaluate(expression,known)
                if value is None: left.append((name,expression))
                else: known[name]=value
            if len(left)==len(waiting): break
            waiting=left
        return known
    for path,text in files.items():
        if path.suffix=='.h': constants(text,shared)
    ids=set()
    for path,text in files.items():
        known=constants(text,dict(shared))
        found=set(known.values()).union(int(v.replace("'",'')) for v in NUMBER.findall(text))
        for terms in SUM.findall(text):
            terms=re.split(r'\s*([*+])\s*',terms)
            for end in range(3,len(terms)+1,2):
                value=evaluate(''.join(terms[:end]),known)
                if value is None:
                    # 「基数+席位」的发布键，两席各一个。
                    base=evaluate(''.join(terms[:end-2]),known)
                    if base is not None and base>=1000 and terms[end-2]=='+': found.add(base+1)
                    break
                found.add(value)
        ids.update(v for v in found if 0<v<2**31)
    return ids

def collected():
    """collect32 在当前引擎上实跑收来的编号：来源、招式、要靠空标记存活的监听。"""
    return json.loads((Path(__file__).resolve().parent/'ids.json').read_text())

@lru_cache(None)
def sources():
    db=ENGINE/'scripts/data/processed/seer_unity.sqlite'
    with sqlite3.connect(db.as_uri()+'?mode=ro',uri=True) as con:
        ids={v for v, in con.execute('select id from effect_info union select effect_id from effect_icon') if v and v>0}
    listed=[v['id'] for part in ('layers','first','states') for v in PUBLIC[part]]
    ids=ids.union(engine_scan(),collected()['sources'],listed,range(NAMED,NAMED+len(NAMES)))
    if UNKNOWN in ids or any(MOVED<=v<MOVED+UNKNOWN_MOVE+1 for v in ids): raise RuntimeError('引擎用了留给未知编号或招式段的号，换一段')
    return ids|{UNKNOWN}

def moves(entries):
    """名单里的招，加上引擎实际造出、换出的招。"""
    return {m for v in entries for m in v['skills']}.union(collected()['moves'],[UNKNOWN_MOVE])

def carried(moves):
    """这些招带的全部效果编号，按引擎自带的数据库。"""
    with sqlite3.connect((ENGINE/'scripts/data/processed/seer_unity.sqlite').as_uri()+'?mode=ro',uri=True) as con:
        rows=dict(con.execute('select id,side_effect from moves'))
    return sorted({v for m in moves for v in json.loads(rows.get(m) or '[]') if v>0})

def tables(pool):
    """观察器用的公开口径和词表，随建局参数传入。"""
    seen=collected()
    return dict(mark_names={v:NAMED+i for i,v in enumerate(NAMES)},sources=sorted(pool.source_ids),
                pets=sorted(pool.known_pets),moves=sorted(pool.move_ids),guarded=seen['guarded'],carried=carried(pool.move_ids),
                origins=seen['origins'],first=seen['first'],start=seen['start'],public=PUBLIC,
                unknown=dict(source=UNKNOWN,move=UNKNOWN_MOVE,pet=UNKNOWN_PET,moved=MOVED))
