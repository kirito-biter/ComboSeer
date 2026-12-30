// 珀萝 effect_info 2601 比较符与 606 共用 param 7，0 高于、1 低于。
#include "common.h"
#include "../add19_state.h"
#include <primitives/battle_primitives.h>
namespace {
using namespace add19;
EffectResult compare(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=5,2601,a,"比较、概率、异常");
    auto v=a.int_args;
    int s=v[0],t=v[1],i=ctx->roundChoice[s][1],j=ctx->roundChoice[t][1];
    if(ctx->roundChoice[t][0]!=1||i<0||i>=5||j<0||j>=5)return EffectResult::kOk;
    int diff=ctx->getPet(t).skills[j].power-ctx->getPet(s).skills[i].power;
    if(v[2]==0?diff>0:diff<0)
        g_core->apply_anomaly_checked(ctx,t,v[4],random_anomaly_duration(),s,v[3],ChanceSource::Skill);
    return EffectResult::kOk;
}
EffectResult fatal(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=4,1673,a,"概率、保底");
    auto v=a.int_args;
    if(!roll_skill_percent(*ctx,1673,0,v[0],v[1],v[2])||
        g_core->force_hp_to_zero(ctx,v[1],v[0])!=HpZeroResult::EXECUTED)ctx->ws.damage_floor[v[0]]=v[3];
    return EffectResult::kOk;
}
EffectResult trap(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0];
    ctx->event_center_.register_watcher(EventType::EVENT_SKILL_INVALID,s,ctx->roundCount,1,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.actor==s)b->rule_center_.grant_switch_lock(s,2280,1-s,1,b->roundCount+1,
                EffectScope::ON_STAGE,b->round_effect_valid_id[1-s]);
        },WatcherScope::ON_STAGE,ctx->watcher_valid_id[s],2280);
    return EffectResult::kOk;
}
EffectResult curtain(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0],t=1-s,i=phase(ctx,s);
    if(i<0||i>=4)return EffectResult::kOk;
    auto& foe=ctx->getPet(t);
    std::vector<std::pair<int,int>> options;
    int last=-1;
    bool exists=false;
    for(int j=0;j<6;++j){
        auto& p=ctx->seerRobot[t].elfPets[j];
        if(p.hp<=0)continue;
        exists|=count(p,murder[i])>0;
        last=std::max(last,latest(p));
        for(int k=0;k<4;k++)if(count(p,murder[k]))options.emplace_back(j,k);
    }
    if(!exists)set(foe,murder[i],1);
    else if(latest(foe)<0){
        auto [slot,k]=options[choose_skill_range(*ctx,2600,0,s,t,0,int(options.size())-1)];
        set(ctx->seerRobot[t].elfPets[slot],murder[k],0);
        set(foe,murder[k],1);
        if(k==last)for(int n=0;n<=i&&n<3;n++)reward(ctx,s,n,g_core);
    }
    return EffectResult::kOk;
}
SKILL_EFFECT(2601,compare)
SKILL_EFFECT(1673,fatal)
SKILL_EFFECT(2280,trap)
SKILL_EFFECT(2600,curtain)
}
