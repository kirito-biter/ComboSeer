// effect_info 1642–1650. See effect_des 391–398, scenario 10704.
#include "common.h"
#include "../add07_marks.h"
#include <primitives/battle_primitives.h>
namespace {
void distribute(BattleContext* ctx,int s,int id,int n){
    fatal07::scatter(ctx,1-s,n,false,[&](int last){return choose_skill_range(*ctx,id,0,s,1-s,0,last);});
}
EffectResult clear(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=4,1642,a,"chance,count");
    int s=a.int_args[0];
    if(g_core->clear_stat_boosts(ctx,1-s)>0 && roll_skill_percent(*ctx,1642,0,s,1-s,a.int_args[2]))
        distribute(ctx,s,1642,a.int_args[3]);
    return EffectResult::kOk;
}
EffectResult punish(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=3,1643,a,"amount");
    int s=a.int_args[0],n=fatal07::cracks(ctx->getPet(1-s));
    if(n)g_core->deal_true_damage(ctx,1-s,n*a.int_args[2],s);
    return EffectResult::kOk;
}
EffectResult wheel(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=5,1644,a,"rounds,statuses,marks");
    int s=a.int_args[0],turns=a.int_args[2],start=ctx->round_effect_start_round(s,turns);
    ctx->event_center_.register_watcher(EventType::EVENT_SKILL_USED,s,start,turns,false,
        [s,start,turns,epoch=ctx->round_effect_valid_id[s],n=a.int_args[3],m=a.int_args[4]](BattleContext* b,const BattleEvent& e){
            if(e.actor!=1-s || e.used_attribute || b->roundCount<start || b->roundCount>=start+turns ||
               b->round_effect_valid_id[s]!=epoch)return;
            if(!g_core->attach_random_anomalies(b,1-s,anomaly_pool_all(),n,100,s,ChanceSource::Skill).landed)
                distribute(b,s,1644,m);
        },WatcherScope::ON_STAGE,ctx->watcher_valid_id[s],1644);
    return EffectResult::kOk;
}
EffectResult boost(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=3,1646,a,"delta");
    int s=a.int_args[0],delta=a.int_args[2]*(fatal07::cracks(ctx->getPet(1-s))?2:1);
    for(int i=0;i<6;++i)g_core->stat_change(ctx,s,i,delta);
    return EffectResult::kOk;
}
EffectResult chance(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=6,1649,a,"chance,multiplier,increment,turns");
    int s=a.int_args[0],n=fatal07::cracks(ctx->getPet(1-s));
    if(roll_skill_percent(*ctx,1649,0,s,1-s,std::min(100,a.int_args[2]+n*a.int_args[4])))
        amp_extra(ctx,s,100*(a.int_args[3]-1));
    else ctx->grant_skill_invalid(s,1-s,-1,1649,SealKind::SEAL_ATTRIBUTE,0,a.int_args[5],true);
    return EffectResult::kOk;
}
EffectResult seed(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=6,1650,a,"chance,count,threshold,bonus");
    int s=a.int_args[0],n=fatal07::cracks(ctx->getPet(1-s));
    if(roll_skill_percent(*ctx,1650,0,s,1-s,a.int_args[2]))
        distribute(ctx,s,1650,a.int_args[3]+(n>=a.int_args[4]?a.int_args[5]:0));
    return EffectResult::kOk;
}
}
SKILL_EFFECT(1642,clear)
SKILL_EFFECT(1643,punish)
SKILL_EFFECT(1644,wheel)
SKILL_EFFECT(1646,boost)
SKILL_EFFECT(1649,chance)
SKILL_EFFECT(1650,seed)
