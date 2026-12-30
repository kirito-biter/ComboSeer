// effect_info 2602,2604–09,2619,2164,1147. 逐条来源和场景见 docs/swarm/66C.md。
// 同一词条的所有载体均走同一个实现。
#include "common.h"
#include "../swarm66C_vessel.h"
namespace {
using namespace vessel66;
using A=const EffectArgs&;
using C=BattleContext;
using R=EffectResult;
constexpr R ok=R::kOk;
R stop(C* ctx,A a){
    ctx->suppress_extra_action(a.int_args[0]);return ok;
}
R breakOrStop(C* ctx,A a){
    EFFECT_ARG_GUARD(a.int_count>=4,2602,a,"状态、禁止行动回合");
    int s=a.int_args[0],t=a.int_args[1];
    bool had=ctx->has_round_effects(t)||ctx->rule_center_.has_round_type(t);
    auto result=g_core->break_round_effects(ctx,t);
    if(result==BreakResult::SUCCESS)
        g_core->apply_anomaly(ctx,t,a.int_args[2],random_anomaly_duration(),s);
    else if(had&&result==BreakResult::IMMUNE){
        int n=a.int_args[3];
        if(acting_side_is_first(ctx)&&n>0){ctx->suppress_extra_action(t);--n;}
        if(n>0)register_next_rounds_effect(ctx,State::BATTLE_ROUND_START,t,2602,n,{t},stop);
    }
    return ok;
}
void convertSkill(C* ctx,int s){
    ctx->ws.skill_element_view[s][0]=223;ctx->ws.skill_element_view[s][1]=0;
}
R piercing(C* ctx,A a){
    int s=a.int_args[0],t=a.int_args[1];
    if(!divine(ctx,s))return ok;
    convertSkill(ctx,s);
    // 只在本击减伤阶段遮蔽减伤，锁伤、挡伤和后续出招不受影响。
    constexpr unsigned bit=1u<<int(DamageEffectCategory::MITIGATE);
    if(!(ctx->getPet(t).damage_suppress_mask&bit)){
        ctx->getPet(t).damage_suppress_mask|=bit;
        ctx->register_damage_effect(DamagePhase::REDUCE_END,t,DamageEffectCategory::AMP,
           [round=ctx->roundCount](C* w,int side){
               if(w->roundCount==round)w->getPet(side).damage_suppress_mask&=~bit;
           });
    }
    return ok;
}
R fifth(C* ctx,A a){
    int s=a.int_args[0];
    if(!divine(ctx,s)&&ctx->getPet(s).soulMark.id==2567&&remaining(ctx,s)>1)transform(ctx,s);
    if(divine(ctx,s))convertSkill(ctx,s);
    return ok;
}
template<int Id> R inverse(C* ctx,A a){
    EFFECT_ARG_GUARD(a.int_count>=5,Id,a,"对象、是否处于、附效参数");
    auto v=a.int_args;int s=v[0],t=v[1],who=v[2]?t:s;
    constexpr auto kind=Id==2606?ImmunityType::ANOMALY:Id==2607?ImmunityType::STAT_DROP:
                        Id==2608?ImmunityType::FIXED_DAMAGE:ImmunityType::PERCENT_DAMAGE;
    bool immune=ctx->is_immune(who,kind,ctx->currentState);
    if constexpr(Id>=2608)immune|=ctx->is_immune(who,ImmunityType::PINK_DAMAGE,ctx->currentState);
    if(immune==bool(v[3]))return ok;
    if constexpr(Id==2606)g_core->apply_anomaly(ctx,t,v[4],random_anomaly_duration(),s);
    if constexpr(Id==2607)for(int i=0;i<6;++i)g_core->stat_drop(ctx,t,i,v[4],s);
    if constexpr(Id>=2608)g_core->deal_pink_damage(ctx,t,v[4],Id==2608?DamageKind::FIXED:DamageKind::PERCENT,s);
    return ok;
}
R noCrit(C* ctx,A a){
    EFFECT_ARG_GUARD(a.int_count>=3&&a.int_args[2]>0,2619,a,"回血分母");
    int s=a.int_args[0];if(!ctx->crit_happened[s])heal_max_hp_fraction(ctx,s,a.int_args[2]);return ok;
}
R siphon(C* ctx,A a){
    EFFECT_ARG_GUARD(a.int_count>=3,2164,a,"每级吸取量");
    int s=a.int_args[0],t=a.int_args[1],levels=0;
    for(int i=0;i<6;++i)levels+=std::max(0,ctx->ability_levels[s][i]);
    if(ctx->has_any_active_abnormal_status(s)||ctx->has_any_active_abnormal_status(t))levels*=2;
    if(levels)g_core->drain_hp_amount(ctx,s,t,levels*a.int_args[2]);
    return ok;
}
R clearSurvivor(C* ctx,A a){
    int t=a.int_args[1];if(ctx->getPet(t).hp>0)g_core->clear_stat_boosts_as(ctx,t,a.int_args[0]);
    return ok;
}
R onSurvive(C* ctx,A a){
    int s=a.int_args[0];
    register_round_effect(ctx,acting_side_is_first(ctx)?State::BATTLE_FIRST_AFTER_ACTION:State::BATTLE_SECOND_AFTER_ACTION,
                          s,1147,1,{s,1-s},clearSurvivor);
    return ok;
}
}
SKILL_EFFECT(2602,breakOrStop)
SKILL_EFFECT(2604,piercing)
SKILL_EFFECT(2605,fifth)
namespace { R inverse2606(C* ctx,A a){return inverse<2606>(ctx,a);} }
SKILL_EFFECT(2606,inverse2606)
namespace { R inverse2607(C* ctx,A a){return inverse<2607>(ctx,a);} }
SKILL_EFFECT(2607,inverse2607)
namespace { R inverse2608(C* ctx,A a){return inverse<2608>(ctx,a);} }
SKILL_EFFECT(2608,inverse2608)
namespace { R inverse2609(C* ctx,A a){return inverse<2609>(ctx,a);} }
SKILL_EFFECT(2609,inverse2609)
SKILL_EFFECT(2619,noCrit)
SKILL_EFFECT(2164,siphon)
SKILL_EFFECT(1147,onSurvive)
