// effect_info 1076、1980、1957、1958；回归 15300/15302/15303。
// 同效所有载体共享，不按招式号判断。
#include "common.h"
#include "../damage_amp.h"
#include "../swarm66D.h"

namespace {
constexpr auto ok=EffectResult::kOk;
EffectResult priority(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],i=c->roundChoice[s][1];
    if(c->roundChoice[s][0]!=1||i<0||i>=5)return ok;
    for(int j=0;j<6;++j)if(c->ability_levels[1-s][j]>0)return ok;
    for(auto& r:c->getPet(s).skills[i].rawEffectRecords)
        if(r.effect_id==1076){c->ws.preemptive_level[s]+=2;break;}
    return ok;
}
void carryPriority(BattleContext* c,int s,int,int id){
    // 1117 同族，在双方先手权判定时只检查当回合选中的技能。
    if(!c->plugin_storage.emplace(10760000+s,1).second)return;
    auto st=State::BATTLE_FIRST_MOVE_RIGHT;
    Effect e(id,0,s,-1,EffectArgs(std::vector<int>{s}),priority);
    auto ce=std::make_unique<ContinuousEffect>(e,st,s,-1,c->roundCount);
    ce->scope_=EffectScope::TEAM;
    ce->source_id_=id;
    c->register_skill_effect(st,s,std::move(ce));
}
EffectResult rebound(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],n=a.int_args[2];
    auto& d=c->resolvedDamage;
    if(d.attackerId!=s||d.defenderId!=1-s||d.final>=a.int_args[1])return ok;
    // 与 191 同层，断回合时免疫和反弹同时消失。
    int epoch=c->round_effect_valid_id[s];
    c->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),0,n,1980,false,EffectScope::ON_STAGE,
        0,1980,ImmunityTier::Modern,[s,epoch](const BattleContext* b,int){
            return b->round_effect_valid_id[s]==epoch;
        });
    c->rule_center_.grant_reflect(s,-1,1980,s,n,EffectScope::ON_STAGE,0,c->round_effect_start_round(s,n));
    return ok;
}
EffectResult below(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_args&&a.int_count>=4,1980,a,"需要伤害阈值与持续回合");
    int s=a.int_args[0];
    auto st=ctx->is_second_mover(s)?State::BATTLE_SECOND_AFTER_ACTION:State::BATTLE_FIRST_AFTER_ACTION;
    Effect e(1980,0,s,1,EffectArgs(std::vector<int>{s,a.int_args[2],a.int_args[3]}),rebound);
    auto ce=std::make_unique<ContinuousEffect>(e,st,s,1,ctx->roundCount);
    ce->source_id_=1980;
    ctx->register_skill_effect(st,s,std::move(ce));
    return ok;
}
EffectResult heal(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    if(pegasus66::active(c,s,pegasus66::feather))
        g_core->heal_amount(c,s,c->getPet(s).numericalBase[NumericalPropertyIndex::HP]);
    return ok;
}
EffectResult doubleAttack(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    if(pegasus66::active(c,s,pegasus66::crown))amp_extra(c,s,100);
    return ok;
}
}
CARRY_EFFECT(1076,carryPriority)
SKILL_EFFECT(1980,below)
SKILL_EFFECT(1957,heal)
SKILL_EFFECT(1958,doubleAttack)
