// effect_info 1538 / 2368–2370；29193、33903、37964。见 docs/add-03.md。
#include "limited_skill.h"
namespace {
using I=NumericalPropertyIndex;
constexpr auto ok=EffectResult::kOk;
EffectResult borrow(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0],t=1-s;
    auto& w=ctx->ws;
    int k=w.skill_type_view[s];
    if(k<0||k>1)return ok;
    int high=std::max(w.getTempAbilityValue(t,I::PHYSICAL_ATTACK),
                      w.getTempAbilityValue(t,I::SPECIAL_ATTACK));
    w.battle_attrs[s][I(k)]=high;
    w.view_levels[s][k]=0;
    return ok;
}
EffectResult purge(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=3,2369,a,"缺封属回合");
    if(acting_side_is_first(ctx))return ok;
    int s=a.int_args[0];
    auto mine=g_core->break_round_effects(ctx,s);
    auto theirs=g_core->break_round_effects(ctx,1-s);
    if(mine==BreakResult::SUCCESS||theirs==BreakResult::SUCCESS)
        ctx->grant_skill_invalid(s,1-s,-1,2369,SealKind::SEAL_ATTRIBUTE,0,a.int_args[2],
                               false,EffectScope::ON_STAGE,EffectWindowKind::NextRounds);
    return ok;
}
EffectResult after(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0],i=a.int_args[1];
    ctx->ws.battle_attrs[1-s][I(i)]=a.int_args[2];
    ctx->ws.view_levels[1-s][i]=a.int_args[3];
    if(!ctx->ws.raw_attack_damage[s])
        g_core->apply_anomaly(ctx,1-s,a.int_args[4],random_anomaly_duration(),s);
    return ok;
}
EffectResult mirror(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=4,2368,a,"缺次数、异常");
    int s=a.int_args[0],status=a.int_args[3];
    ctx->getPet(s).on_stage_storage[2368]=a.int_args[2];
    limited_skill::watch(ctx,s,2368,EventType::EVENT_SKILL_USED,WatcherScope::ON_STAGE,0,
        [s,status](BattleContext* b,const BattleEvent& ev){
            if(ev.actor!=s||ev.used_attribute)return false;
            auto& left=b->getPet(s).on_stage_storage[2368];
            int n=any_int_or(left);
            if(n<=0)return true;
            left=n-1;
            auto& w=b->ws;
            int i=2+w.skill_type_view[s];
            auto& defense=w.battle_attrs[1-s][I(i)];
            auto& level=w.view_levels[1-s][i];
            for(auto st:{State::BATTLE_FIRST_AFTER_ACTION,State::BATTLE_SECOND_AFTER_ACTION}){
                Effect e(2368,0,s,0,EffectArgs(std::vector<int>{s,i,defense,level,status}),&after);
                b->register_skill_effect(st,s,std::make_unique<ContinuousEffect>(e,st,s,1,b->roundCount));
            }
            defense=std::min(w.getTempAbilityValue(s,I::DEFENSE),w.getTempAbilityValue(s,I::SPECIAL_DEFENSE));
            level=0;
            return n==1;
        });
    return ok;
}
EffectResult recover(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=3&&a.int_args[2]>0,2370,a,"缺回血分母");
    int s=a.int_args[0],denom=a.int_args[2];
    for(auto event:{EventType::EVENT_SKILL_INVALID,EventType::EVENT_HIT}){
        limited_skill::watch(ctx,s,2370,event,WatcherScope::ON_STAGE,1,
            [s,event,denom](BattleContext* b,const BattleEvent& ev){
                if(ev.actor!=s)return false;
                bool invalid=event==EventType::EVENT_SKILL_INVALID;
                heal_max_hp_fraction(b,s,invalid?3:denom);
                if(invalid)g_core->apply_anomaly(b,1-s,9,random_anomaly_duration(),s);
                limited_skill::cancel(b,s,2370,invalid?EventType::EVENT_HIT:EventType::EVENT_SKILL_INVALID);
                return true;
            });
    }
    return ok;
}
SKILL_EFFECT(1538,borrow)
SKILL_EFFECT(2368,mirror)
SKILL_EFFECT(2369,purge)
SKILL_EFFECT(2370,recover)
}
STATE_DISPLAY(2368,"蜃阙余尘剩余攻击次数","int")
