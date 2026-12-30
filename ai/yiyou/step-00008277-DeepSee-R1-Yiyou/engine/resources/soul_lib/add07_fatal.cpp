// effect_icon 1746; effect_des 391–398. Marks and cracks live on their target.
#include "common.h"
#include "../add07_marks.h"
#include <primitives/battle_primitives.h>
namespace {
using namespace fatal07;
constexpr int armed=174601, initial=174602, before=174603, faster=174604, pink=174605, pending=174606;
EffectResult beforeMove(BattleContext* c,const EffectArgs& a){
    int t=a.int_args[0],slot=c->roundChoice[t][1];
    if(c->roundChoice[t][0]!=1 || slot<0 || slot>=5)return EffectResult::kOk;
    auto& p=c->getPet(t);
    int n=count(p,slot);
    if(!n)return EffectResult::kOk;
    std::erase_if(p.marks,[slot](const Mark& m){return m.id==392 && m.name==label(slot);});
    auto& skill=p.skills[slot];
    if(n==2 && skill.pp>0)--skill.pp;
    if(n==3)c->rule_center_.grant_hit_invalid(1-t,-1,392,int(HitInvalidMode::kEffectsOnly),1,
        skill.type==SkillType::Attribute,EffectScope::ON_STAGE,0,1,c->roundCount);
    p.on_stage_storage[pending]=n;
    return EffectResult::kOk;
}
EffectResult afterMove(BattleContext* c,const EffectArgs& a){
    int t=a.int_args[0];
    auto& p=c->getPet(t);
    auto& mem=p.on_stage_storage;
    if(mem.count(pending)){
        int n=any_int_or(mem.at(pending));
        mem.erase(pending);
        if(n>0 && n<=3)g_core->deal_true_damage(c,t,resolve_pet_max_hp(p)/(7-n),1-t);
    }
    return EffectResult::kOk;
}
EffectResult roster(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a),t=1-s,slot=c->find_mark_in_roster(s,1746);
    if(slot<0)return EffectResult::kOk;
    auto& host=c->seerRobot[s].elfPets[slot];
    if(host.soulmark_storage.count(armed))return EffectResult::kOk;
    host.soulmark_storage[armed]=true;
    for(auto st:{State::BATTLE_FIRST_BEFORE_SKILL_HIT,State::BATTLE_SECOND_BEFORE_SKILL_HIT,
                 State::BATTLE_FIRST_AFTER_ACTION,State::BATTLE_SECOND_AFTER_ACTION}){
        bool pre=st==State::BATTLE_FIRST_BEFORE_SKILL_HIT || st==State::BATTLE_SECOND_BEFORE_SKILL_HIT;
        Effect e(1746,0,t,-1,EffectArgs(std::vector<int>{t,s}),pre?beforeMove:afterMove);
        auto ce=std::make_unique<ContinuousEffect>(e,st,t,-1,c->roundCount);
        ce->scope_=EffectScope::TEAM;ce->source_id_=1746;
        c->register_soulmark_effect(st,t,std::move(ce));
    }
    c->event_center_.register_watcher(EventType::EVENT_DEATH,s,c->roundCount,0,false,
        [s,t,slot](BattleContext* b,const BattleEvent& e){
            if(e.target==t && e.slot>=0 && e.slot<6)
                std::erase_if(b->seerRobot[t].elfPets[e.slot].marks,[](auto& m){return m.id==391 || m.id==392;});
            if(e.target!=s || e.slot==slot || e.slot<0 || e.slot>=6)return;
            // Pink damage records the landed hit, but does not update last_damage_actor.
            const auto& hit=b->last_landed_hit[s][e.slot];
            const bool pinkKO=hit.valid && hit.round==b->roundCount && hit.amount>0 &&
                (hit.kind==int(DamageKind::FIXED) || hit.kind==int(DamageKind::PERCENT) ||
                 hit.kind==int(DamageKind::PERCENT_VALUE));
            if((pinkKO?hit.actor:e.actor)!=t)return;
            auto& p=b->getPet(t);
            if(p.hp<=0)return;
            if(auto* m=find_mark(p,"致命裂痕"))m->count=std::min(3,m->count+1);
            else p.marks.emplace_back(391,"致命裂痕",1);
        },WatcherScope::TEAM);
    c->register_pink_damage_effect(PinkDamagePhase::AMP,t,[t](BattleContext* b,int){
        auto& d=b->resolvedPink;
        int n=cracks(b->getPet(t));
        if(d.target==t && n>=1)d.final+=d.final/4;
        if(d.actor==t && n>=2)d.final-=d.final/4;
    },EffectScope::TEAM);
    return EffectResult::kOk;
}
EffectResult enterFatal(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a),t=1-s;
    auto& p=c->getPet(s);
    if(!p.soulmark_storage.count(initial)){
        p.soulmark_storage[initial]=true;
        int live=0;
        for(auto& foe:c->seerRobot[t].elfPets)live+=foe.hp>0 && !foe.is_locked;
        scatter(c,t,live>3?15:5,true,[&](int last){return choose_soul_range(*c,1746,0,s,t,0,last);});
    }
    int n=cracks(c->getPet(t));
    for(auto k:{ImmunityType::ANOMALY,ImmunityType::STAT_DROP})
        c->grant_immunity(s,k,coverage_all(),0,1,0,true,EffectScope::ON_STAGE,0,1746);
    if(n>=2)c->grant_immunity(s,ImmunityType::DAMAGE,coverage_all(),0,1,0,true,EffectScope::ON_STAGE,0,1746);
    else if(n==1)c->register_damage_effect(DamagePhase::BLOCK,s,DamageEffectCategory::BLOCK,
        [s,r=c->roundCount](BattleContext* b,int){
            auto& d=b->resolvedDamage;
            if(b->roundCount==r && d.defenderId==s && d.isCrit)d.final=0;
        });
    // 官方1746第三层无效对手的攻击技能，不能被常规穿盔穿过。
    if(n>=3)c->grant_skill_invalid(s,t,-1,1746,SealKind::SEAL_ATTACK,0,1,false);
    return EffectResult::kOk;
}
EffectResult update(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a),t=1-s,n=cracks(c->getPet(t));
    if(n>=1)c->ws.damage_add_pct[s]+=25;
    if(n>=2)c->ws.damage_reduce_add[s][0]+=25;

    if(!onstage_has_soul_mark(c,s,1746))return EffectResult::kOk;
    auto& p=c->getPet(s);
    auto& m=p.on_stage_storage;
    m[before]=p.hp;

    if(m.erase(pink))c->grant_immunity(s,ImmunityType::PINK_DAMAGE,coverage_all(),0,1,0,true,EffectScope::ON_STAGE,0,1746);
    return EffectResult::kOk;
}
// 裂痕和上轮失血带来的修正均在先手权判定时结算。
EffectResult priorityFatal(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);
    if(cracks(c->getPet(1-s))>=3)--c->ws.preemptive_level[1-s];
    if(onstage_has_soul_mark(c,s,1746) && c->getPet(s).on_stage_storage.erase(faster))
        ++c->ws.preemptive_level[s];
    return EffectResult::kOk;
}
EffectResult finishFatal(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);
    auto& p=c->getPet(s);
    auto& m=p.on_stage_storage;
    if(!m.count(before))return EffectResult::kOk;
    int hp=any_int_or(m.at(before));
    // 时点一览 §7 末：触发轮加后续两轮，最后一轮的 §8、§9 已经可以断回合。
    if(p.hp>hp)c->grant_immunity(s,ImmunityType::BREAK,coverage_all(),0,3,0,true,
        EffectScope::ON_STAGE,0,1746,ImmunityTier::Modern,
        [last=c->roundCount+2](const BattleContext* b,int){
            return b->roundCount<last || (b->roundCount==last &&
                   b->currentState<=State::BATTLE_ROUND_REDUCTION_NEW_ROUND_END);
        });
    if(p.hp<hp)m[faster]=true;
    if(2*p.hp<resolve_pet_max_hp(p))m[pink]=true;
    return EffectResult::kOk;
}
}
SOUL_PROGRAM(1746,{SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,&roster,false,false,SoulScope::ROSTER),
 SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,&enterFatal),
 SoulMarkNodeRef(State::BATTLE_ROUND_START,&update,false,false,SoulScope::ROSTER),
 SoulMarkNodeRef(State::BATTLE_FIRST_MOVE_RIGHT,&priorityFatal,false,false,SoulScope::ROSTER),
 SoulMarkNodeRef(State::BATTLE_ROUND_END,&finishFatal)})
