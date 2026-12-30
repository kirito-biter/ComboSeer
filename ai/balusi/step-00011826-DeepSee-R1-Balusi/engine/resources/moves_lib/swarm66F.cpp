// effect_info 1490/2050/2051/2336. See scenarios 15501 and 15505.
#include "common.h"
#include "add09_carrier.h"
#include "../swarm66F_marks.h"
namespace {
EffectResult predator_or_invalid(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=5,1490,a,"概率、状态、回合");
    auto v=a.int_args;
    int s=v[0],t=v[1];
    const bool applied=is_predator(ctx,s)&&anomaly_triggered(g_core->apply_anomaly_checked(
        ctx,t,v[3],random_anomaly_duration(),s,v[2],ChanceSource::Skill));
    if(!applied)ctx->grant_skill_invalid(s,t,ctx->on_stage[s],1490,
        SealKind::SEAL_ATTRIBUTE_HIT,0,v[4],false);
    return EffectResult::kOk;
}
EffectResult stop_priority(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=5,2050,a,"次数、两个先制等级");
    auto v=a.int_args;
    ctx->rule_center_.grant_seal(v[0],ctx->on_stage[v[0]],2050,v[1],SealKind::SEAL_ALL,
        v[2],0,false,EffectScope::ON_STAGE,
        [lo=v[3],hi=v[4]](BattleContext* b,int user,int,bool){
            int p=b->ws.preemptive_level[user];
            return p==lo || p==hi;
        });
    return EffectResult::kOk;
}
// 2051 is inherent. Listen before the first attempt, including the invalid
// branch where hit effects (including the sacrifice) never run.
void miss_marks(BattleContext* ctx,int s,int,int id){
    if(!ctx->plugin_storage.try_emplace(6620510+s,true).second)return;
    swarm66_marks::install(ctx);
    ctx->event_center_.register_watcher(EventType::EVENT_SKILL_INVALID,s,ctx->roundCount,0,false,
        [s,id](BattleContext* b,const BattleEvent& e){
            if(e.actor!=s)return;
            int i=b->executing_skill_slot(s);
            if(i<0||i>=5)return;
            for(auto& r:b->getPet(s).skills[i].rawEffectRecords)if(r.effect_id==id){
                add_mark(b->getPet(s).marks,swarm66_marks::cut,"刻",1);
                swarm66_marks::put_trace(b,1-s);
                break;
            }
        },WatcherScope::TEAM,0,id,BattleCallbackCopy::Audited);
}
EffectResult clear_both(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=3,2336,a,"每方额外增伤");
    int n=0,s=a.int_args[0],epoch=ctx->round_effect_valid_id[s];
    for(int i:{a.int_args[0],a.int_args[1]})
        n+=g_core->break_round_effects(ctx,i)==BreakResult::SUCCESS;
    // 1414 同一动作仍要结算。保留本招已排入的行动后一次性子句。
    if(epoch!=ctx->round_effect_valid_id[s]){
        State after=ctx->is_second_mover(s)?State::BATTLE_SECOND_AFTER_ACTION:State::BATTLE_FIRST_AFTER_ACTION;
        for(auto st:{ctx->currentState,after})
            for(auto& [key,node]:ctx->skills_effects.at(st,s))
                if(node->valid_id_==epoch&&node->isActionOneShot()&&node->getRegisteredRound()==ctx->roundCount)
                    node->valid_id_=ctx->round_effect_valid_id[s];
    }
    if(n)amp_extra(ctx,a.int_args[0],n*a.int_args[2]);
    return EffectResult::kOk;
}
}
SKILL_EFFECT(1490,predator_or_invalid)
SKILL_EFFECT(2050,stop_priority)
CARRY_EFFECT(2051,miss_marks)
SKILL_EFFECT(2336,clear_both)
STATE_DISPLAY(6620510,"刻痕监听 P0","bool")
STATE_DISPLAY(6620511,"刻痕监听 P1","bool")
