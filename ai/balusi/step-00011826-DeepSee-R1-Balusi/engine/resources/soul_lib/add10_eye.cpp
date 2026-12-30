// effect_icon 1375 / 2347。伙伴版按技能伤害逐次吸取，旧版按轮反弹。
#include "common.h"
#include <primitives/battle_primitives.h>
namespace {
EffectResult entryEye(BattleContext* c,const EffectArgs& a){
    if(c->is_boss_challenge)return EffectResult::kOk;
    int s=a.int_args[0];
    auto& p=c->getPet(s);
    if(c->on_stage[s]!=a.int_args[2] || (p.soulMark.id!=1375 && p.soulMark.id!=2347))return EffectResult::kOk;
    auto& mem=p.soulmark_storage;
    const auto& row=p.soulMark.args.owned_int_args;
    bool partner=p.soulMark.id==2347;
    mem.erase(234701);
    if(mem.count(255900))c->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),
        1ULL<<23,0,255900,true,EffectScope::ON_STAGE,0,2559);
    if(partner)c->event_center_.register_watcher(EventType::EVENT_TAKE_DAMAGE,s,c->roundCount,0,false,
        [s,n=row.at(0)](BattleContext* b,const BattleEvent& ev){
            if(ev.target!=s || ev.amount<=0 || (ev.damage_kind!=int(DamageKind::NORMAL) &&
               ev.damage_kind!=int(DamageKind::ATTRIBUTE)))return;
            auto& me=b->getPet(s);
            me.soulmark_storage[234702]=b->roundCount;
            if(me.hp<=0)return;
            (void)g_core->drain_hp_amount(b,s,1-s,n);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2347);
    return EffectResult::kOk;
}
EffectResult eye(BattleContext* c,const EffectArgs& a){
    if(c->is_boss_challenge)return EffectResult::kOk;
    int s=a.int_args[0],t=1-s;
    auto& p=c->getPet(s);
    if(c->on_stage[s]!=a.int_args[2] || (p.soulMark.id!=1375 && p.soulMark.id!=2347))return EffectResult::kOk;
    auto& mem=p.soulmark_storage;
    const auto& row=p.soulMark.args.owned_int_args;
    bool partner=p.soulMark.id==2347;
    bool first=(c->preemptive_right==PreemptiveRight::SEER_ROBOT_2?1:0)==s;
    if(c->currentState==State::BATTLE_FIRST_MOVE_RIGHT){
        if(any_int_or(mem[234701],-1)==c->roundCount)c->ws.preemptive_level[s]+=row.at(4);
    }else if(c->currentState==State::BATTLE_ROUND_END){
        bool hurt=partner?any_int_or(mem[234702],-1)==c->roundCount:c->ws.round_taken_attack_damage[s]>0;
        if(!hurt){
            int chance=row.at(1);
            if(chance)g_core->apply_anomaly_checked(c,t,partner?23:6,
                choose_soul_range(*c,p.soulMark.id,1,s,t,2,3),s,chance,ChanceSource::SoulMark);
        }else if(!partner){
            g_core->fixed_damage(c,t,row.at(0));
            g_core->heal_amount(c,s,row.at(0));
        }
        if(partner && first && c->ws.skill_used[s] &&
           (!c->ws.skill_used[t] || c->ws.skill_type_view[t]==int(SkillType::Attribute)))
            g_core->drain_hp(c,s,t,row.at(3));
    }else if(first){
        int i=c->roundChoice[t][1];
        if(c->roundChoice[t][0]==1 && i>=0 && i<5 && c->getPet(t).skills[i].type!=SkillType::Attribute)
            c->ws.dodge_rate[s]+=row.at(2)/100.f;
        if(!partner)c->ws.crit_rate_add[s]+=row.at(3);
    }else{
        c->ws.must_crit[s]=true;
        mem[234701]=c->roundCount+1;
    }
    return EffectResult::kOk;
}
#define EYE_NODES {SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,entryEye), \
    SoulMarkNodeRef(State::BATTLE_FIRST_MOVE_RIGHT,eye), \
    SoulMarkNodeRef(State::BATTLE_FIRST_ACTION_START,eye), \
    SoulMarkNodeRef(State::BATTLE_SECOND_ACTION_START,eye), \
    SoulMarkNodeRef(State::BATTLE_ROUND_END,eye)}
}
SOUL_PROGRAM(1375,EYE_NODES)
SOUL_PROGRAM(2347,EYE_NODES)
