// 66B，effect_info 1858/1859、2624–2630。参数由技能表切片，不按载体编号判断。
//
#include "limited_skill.h"
#include "../swarm66B.h"
namespace {
using C=BattleContext;
using A=const EffectArgs&;
using R=EffectResult;
constexpr auto ok=R::kOk;

R spear(C* ctx,A a){
    EFFECT_ARG_GUARD(a.int_count>=3,1858,a,"fixed");
    int s=a.int_args[0],n=0;
    for(int i=0;i<6;++i)n+=ctx->ability_level(s,i)!=0;
    for(int i=0;i<=kOfficialAbnormalStatusMaxId;++i)n+=g_core->has_active_anomaly(ctx,s,i);
    n=std::max(n,any_int_or(ctx->getPet(s).soulmark_storage[swarm66::courage]));
    if(n)g_core->deal_pink_damage(ctx,1-s,n*a.int_args[2],DamageKind::FIXED,s);
    return ok;
}
R courageBreak(C* ctx,A a){
    EFFECT_ARG_GUARD(a.int_count>=3,1859,a,"true");
    int s=a.int_args[0];
    if(g_core->break_round_effects(ctx,1-s)==BreakResult::SUCCESS ||
       any_int_or(ctx->getPet(s).soulmark_storage[swarm66::courage])>=7)
        g_core->deal_true_damage(ctx,1-s,a.int_args[2],s);
    return ok;
}
R convert(C* ctx,A a){
    int s=a.int_args[0];
    auto& m=ctx->getPet(s).on_stage_storage;
    int n=1+any_int_or(m[swarm66::insight]);
    m.erase(swarm66::insight);
    m[swarm66::change]=ctx->round_effect_start_round(s,n,EffectWindowKind::InRounds)+n-1;
    return ok;
}
R invert(C* ctx,A a){
    EFFECT_ARG_GUARD(a.int_count>=3,2625,a,"count");
    int s=a.int_args[0],t=1-s;
    //
    // 2625 的次数封攻跟在反转失败后的消强分支，断回合成功本身不封攻。
    if(g_core->stat_boost_reversal(ctx,t)==StatReversalResult::REVERSED){
        g_core->break_round_effects(ctx,t);
        return ok;
    }
    bool clear=g_core->clear_stat_boosts_as(ctx,t,s)>0;
    if(clear)ctx->grant_skill_invalid(t,t,ctx->on_stage[t],2625,SealKind::SEAL_ATTACK,a.int_args[2],0,false);
    return ok;
}
R dark(C* ctx,A a){
    int s=a.int_args[0],t=1-s;
    // 2626 只认封属。603 忽略的是天机条件，总账 4971 T22 未封属也没有改系。
    if(ctx->rule_center_.has_seal_kind(t,SealKind::SEAL_ATTRIBUTE,ctx->roundCount) ||
       ctx->rule_center_.has_seal_kind(t,SealKind::SEAL_ATTRIBUTE_HIT,ctx->roundCount) ||
       ctx->rule_center_.has_seal_kind(t,SealKind::SEAL_ALL,ctx->roundCount)){
        ctx->ws.view_elementalAttributes[t][0]=ctx->elf_element_view[t][0]=13;
        ctx->ws.view_elementalAttributes[t][1]=ctx->elf_element_view[t][1]=0;
    }
    return ok;
}
void thisMove(C* ctx,int s,int id,State st,EffectFn fn,std::vector<int> args){
    Effect e(id,0,s,1,EffectArgs(std::move(args)),fn);
    auto ce=std::make_unique<ContinuousEffect>(e,st,s,1,ctx->roundCount);
    ce->once_=true;
    ce->source_id_=id;
    ctx->register_skill_effect(st,s,std::move(ce));
}
R prepareDark(C* ctx,A a){
    int s=a.int_args[0];
    for(auto st:{State::BATTLE_FIRST_BEFORE_SKILL_HIT,State::BATTLE_SECOND_BEFORE_SKILL_HIT})
        thisMove(ctx,s,2626,st,dark,{s,1-s});
    return ok;
}
int boostPercent(C* ctx,A a){
    int n=0;
    for(int i=0;i<6;++i)n+=std::max(0,int(ctx->ability_level(a.int_args[1],i)));
    return std::min(a.int_args[3],n*a.int_args[2]);
}
R extra(C* ctx,A a){
    EFFECT_ARG_GUARD(a.int_count>=4,2627,a,"per,cap");
    int n=boostPercent(ctx,a),s=a.int_args[0];
    if(n)g_core->deal_pink_damage(ctx,1-s,max_hp_of(ctx,1-s)*n/100,DamageKind::PERCENT_VALUE,s);
    return ok;
}
R next(C* ctx,A a){
    EFFECT_ARG_GUARD(a.int_count>=4,2628,a,"per,cap");
    int n=boostPercent(ctx,a),s=a.int_args[0];
    if(!n)return ok;
    auto& m=ctx->getPet(s).on_stage_storage;
    m[262801]=n;
    if(m.count(262802))return ok;
    m[262802]=true;
    ctx->register_damage_effect(DamagePhase::REDUCE_PCT,s,DamageEffectCategory::MITIGATE,
        [s](C* b,int){
            auto& d=b->resolvedDamage;
            if(d.defenderId!=s||!d.isRed||d.isDirect||d.final<=0)return;
            auto& m=b->getPet(s).on_stage_storage;
            if(m.count(262801)){d.reduce_general(any_int_or(m[262801]));m.erase(262801);}
        },EffectScope::ON_STAGE,BattleCallbackCopy::Audited);
    return ok;
}
R award(C* ctx,A a){
    int s=a.int_args[0];
    if(ctx->getPet(1-s).hp<=0 && ctx->last_damage_actor[1-s][ctx->on_stage[1-s]]==s){
        auto& n=ctx->getPet(s).on_stage_storage[swarm66::insight];
        n=any_int_or(n)+a.int_args[2];
    }
    return ok;
}
R kill(C* ctx,A a){
    EFFECT_ARG_GUARD(a.int_count>=3,2629,a,"insight");
    int s=a.int_args[0];
    thisMove(ctx,s,2629,State::BATTLE_OPPONENT_DEFEAT_STATUS,award,{s,1-s,a.int_args[2]});
    return ok;
}
R restore(C* ctx,A a){
    int s=a.int_args[0],t=1-s;
    int red=ctx->resolvedDamage.attackerId==s?ctx->resolvedDamage.final:0;
    if(red<=0)return ok;
    int before=ctx->getPet(s).hp;
    g_core->heal_amount(ctx,s,red*a.int_args[2]/100);
    int recovered=ctx->getPet(s).hp-before;
    if(recovered>0 && ctx->getPet(t).hp*100<max_hp_of(ctx,t)*a.int_args[3])
        g_core->deal_pink_damage(ctx,t,recovered*a.int_args[4]/100,DamageKind::PERCENT_VALUE,s);
    return ok;
}
R after(C* ctx,A a){
    EFFECT_ARG_GUARD(a.int_count>=5,2630,a,"heal,threshold,pink");
    int s=a.int_args[0];
    thisMove(ctx,s,2630,ctx->is_second_mover(s)?State::BATTLE_SECOND_AFTER_ACTION:State::BATTLE_FIRST_AFTER_ACTION,
        restore,{s,1-s,a.int_args[2],a.int_args[3],a.int_args[4]});
    return ok;
}
SKILL_EFFECT(1858,spear)
SKILL_EFFECT(1859,courageBreak)
SKILL_EFFECT(2624,convert)
SKILL_EFFECT(2625,invert)
SKILL_EFFECT(2626,prepareDark)
SKILL_EFFECT(2627,extra)
SKILL_EFFECT(2628,next)
SKILL_EFFECT(2629,kill)
SKILL_EFFECT(2630,after)
}
