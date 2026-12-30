// effect_icon 1963，DES 197/198。浪潮用背包节点，战斗修正只在场。11502。
#include "common.h"
namespace {
constexpr int seal=198,visit=196300,initial=196301,fast=196302,tier=196303;
EffectResult tide(BattleContext* c,const SoulNodeArgs& a){
    auto& p=c->seerRobot[a.owner].elfPets[a.host_slot];
    // effect_des 198：宿主倒下不再发印，已发的那一批仍在下一次潮点过期。
    if(p.hp<=0){
        if((c->roundCount+1)%10==0)
            for(auto& q:c->seerRobot[a.opp].elfPets)remove_mark(q.marks,seal);
        return EffectResult::kOk;
    }
    auto& stamp=p.soulmark_storage[196304];
    if(any_int_or(stamp,-1)==c->roundCount)return EffectResult::kOk;
    stamp=c->roundCount;
    for(int i=0;i<6;i++){
        auto& q=c->seerRobot[a.opp].elfPets[i];
        if(q.id<=0)continue;
        auto& n=q.soulmark_storage[visit];
        int total=any_int_or(n)+(i==c->on_stage[a.opp]);
        if((c->roundCount+1)%10==0){
            remove_mark(q.marks,seal);
            if(total)add_mark(q.marks,seal,"缔结印记",total);
            total=0;
        }
        n=total;
    }
    return EffectResult::kOk;
}
EffectResult enter(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner;
    c->register_pink_damage_effect(PinkDamagePhase::REDUCE_EXTRA,s,
        [s](BattleContext* b,int){
            auto& d=b->resolvedPink;
            if(d.actor==1-s&&d.target==s&&any_int_or(b->getPet(s).on_stage_storage[tier])>=5)
                d.final=d.final*70/100;
        },EffectScope::ON_STAGE,BattleCallbackCopy::Audited);
    return EffectResult::kOk;
}
EffectResult cost(BattleContext* c,const EffectArgs& a){
    // 此时才提交对手动作。先行动的缔笙若断掉对手的双耗，旧节点已作废。
    c->ws.skill_pp_cost_multiplier[a.int_args[0]]*=2;
    return EffectResult::kOk;
}
EffectResult start(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner,f=1-s;
    auto& p=c->getPet(s);
    auto& q=c->getPet(f);
    p.on_stage_storage[initial]=q.hp;
    int n=get_mark_count(q,"缔结印记");
    p.on_stage_storage[tier]=n;
    if(n>=1){
        for(auto st:{State::BATTLE_FIRST_ACTION_START,State::BATTLE_SECOND_ACTION_START}){
            Effect e(1963,0,f,1,EffectArgs(std::vector<int>{f}),cost);
            auto ce=std::make_unique<ContinuousEffect>(e,st,f,1,c->roundCount);
            ce->source_id_=1963;
            c->register_soulmark_effect(st,f,std::move(ce));
        }
    }
    if(n>=3)c->ws.damage_reduce_mul[s][3]=30;
    // effect_icon 1963「无法通过其技能恢复」。不能按行动阶段拦截魂印、套装。
    if(n>=7)c->ws.skill_heal_conversion[f]={3,c->watcher_valid_id[s],c->watcher_valid_id[f]};
    if(p.hp==resolve_pet_max_hp(p))
        c->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),0,1,1963,true,EffectScope::ON_STAGE,0,1963,ImmunityTier::Ancient);
    else p.on_stage_storage[196305]=c->roundCount;
    return EffectResult::kOk;
}
EffectResult pierce(BattleContext* c,const SoulNodeArgs& a){
    if(any_int_or(c->getPet(a.owner).on_stage_storage[196305],-1)==c->roundCount)
        c->ws.boost_pierced[a.opp]=true;
    return EffectResult::kOk;
}
EffectResult order(BattleContext* c,const SoulNodeArgs& a){
    if(any_int_or(c->getPet(a.owner).on_stage_storage[fast],-1)==c->roundCount)
        ++c->ws.preemptive_level[a.owner];
    return EffectResult::kOk;
}
EffectResult end(BattleContext* c,const SoulNodeArgs& a){
    auto& p=c->getPet(a.owner);
    int h=c->getPet(a.opp).hp,before=any_int_or(p.on_stage_storage[initial],-1);
    if(before<0)return EffectResult::kOk;
    if(h<=before)p.on_stage_storage[fast]=c->roundCount+1;
    if(h>=before)g_core->heal_amount(c,a.owner,resolve_pet_max_hp(p)/3);
    return EffectResult::kOk;
}
}
SOUL_PROGRAM(1963,{
    SOUL_NODE(State::OPERATION_ENTER_EXIT_STAGE,&enter,false,false,SoulScope::STAGE,true),
    SOUL_NODE(State::BATTLE_ROUND_REDUCTION_NEW_ROUND_END,&tide,false,false,SoulScope::ROSTER,true),
    SOUL_NODE(State::BATTLE_ROUND_START,&start,false,false,SoulScope::STAGE,true),
    SOUL_NODE(State::BATTLE_FIRST_BEFORE_SKILL_HIT,&pierce,false,false,SoulScope::STAGE,true),
    SOUL_NODE(State::BATTLE_SECOND_BEFORE_SKILL_HIT,&pierce,false,false,SoulScope::STAGE,true),
    SOUL_NODE(State::BATTLE_FIRST_MOVE_RIGHT,&order,false,false,SoulScope::STAGE,true),
    SOUL_NODE(State::BATTLE_ROUND_END,&end,false,false,SoulScope::STAGE,true)
});
