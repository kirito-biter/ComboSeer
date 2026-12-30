// effect_info 2580–2589，原库 29467、38566–38568。见 docs/add-20.md。
#include "foe_bound.h"
#include "limited_skill.h"
#include "../add20_rong.h"
#include <primitives/battle_primitives.h>
namespace {
using namespace rong20;
EffectResult cleanse(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=3,2580,a,"缺锁换时长");
    int s=a.int_args[0],n=a.int_args[2];
    int removed=axe(ctx->getPet(s))?g_core->dispel_active_anomalies(ctx,s):g_core->clear_stat_boosts(ctx,1-s);
    if(removed>0)ctx->rule_center_.grant_switch_lock(s,2580,1-s,n,ctx->round_effect_start_round(s,n),
                                                 EffectScope::ON_STAGE,ctx->round_effect_valid_id[s]);
    return EffectResult::kOk;
}
EffectResult swap_lead(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=4,2581,a,"缺次数");
    int s=a.int_args[0];
    auto& p=ctx->getPet(s);
    if(!paired(p))return EffectResult::kOk;
    // 换位在技能效果时，行动后扣费不能扣到新主位。
    auto& w=ctx->ws;
    int index=ctx->roundChoice[s][1];
    if(!w.skill_pp_cost_consumed[s] && index>=0 && index<5 && p.skills[index].id==38568){
        auto& pp=p.skills[index].pp;
        if(pp>0)pp=std::max(0,pp-std::max(0,w.skill_pp_cost_multiplier[s]));
        w.skill_pp_cost_consumed[s]=true;
    }
    exchange(p,false);
    p.soulmark_storage[typeLeft]=a.int_args[axe(p)?2:3];
    return EffectResult::kOk;
}
void ignore_pp(BattleContext* ctx,int s,int,int id){
    for(auto& p:ctx->seerRobot[s].elfPets)for(auto& skill:p.skills)
        for(auto& r:skill.rawEffectRecords)if(r.effect_id==id)
            skill.register_usability_effect(id,SkillUsabilityEffectType::IgnorePP);
}
EffectResult feather(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0],t=1-s;
    bool plus=marked(ctx->getPet(t));
    //
    if(axe(ctx->getPet(s)))ctx->grant_skill_invalid(s,t,ctx->on_stage[s],2583,
        SealKind::SEAL_ATTRIBUTE,0,1+int(plus),true);
    else g_core->apply_anomaly(ctx,t,int(plus?AbnormalStatusId::Crippled:AbnormalStatusId::Fatigue),1,s);
    return EffectResult::kOk;
}
EffectResult guard(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=5,2585,a,"缺免疫回合或次数");
    int s=a.int_args[0];auto& t=ctx->getPet(1-s);
    if(any_int_or(t.on_stage_storage[verdict]))
        g_core->seal_skill(ctx,s,1-s,2585,false,true,0,a.int_args[2],true,-1,
                           EffectScope::ON_STAGE,false,100,false);
    if(get(t,chain)){
        g_core->seal_skill(ctx,s,1-s,2585,false,true,a.int_args[3],0,true,-1,
                           EffectScope::ON_STAGE,false,100,false);
        ctx->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),0,0,0,false,EffectScope::ON_STAGE,a.int_args[4],2585);
    }
    return EffectResult::kOk;
}
EffectResult pierce(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=4,2586,a,"缺次数或比例");
    auto& p=ctx->getPet(a.int_args[0]);
    p.on_stage_storage[ignoreLeft]=a.int_args[2];p.on_stage_storage[ignorePct]=a.int_args[3];
    return EffectResult::kOk;
}
EffectResult dawn(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=6&&a.int_args[3]>0,2588,a,"缺增幅或出战参数");
    int s=a.int_args[0];
    if((ctx->preemptive_right==PreemptiveRight::SEER_ROBOT_2?1:0)==s){
        // 帝皇之戎 M2-2，参考 spirits/4950:669，首登 +200%，从再次出战起扣。
        int times=std::max(0,get(ctx->getPet(s),entries)-1)/a.int_args[3];
        ctx->ws.damage_add_pct[s]+=std::max(a.int_args[5],a.int_args[2]-times*a.int_args[4]);
    }
    return EffectResult::kOk;
}
EffectResult convert(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0];auto& p=ctx->getPet(s);
    p.on_stage_storage[execution]=ctx->roundCount;
    if(axe(p))limited_skill::watch(ctx,s,2589,EventType::EVENT_TAKE_DAMAGE,WatcherScope::ON_STAGE,1,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.actor!=s||e.target!=1-s||e.damage_kind!=int(DamageKind::NORMAL))return false;
            g_core->heal_amount(b,s,e.amount);return true;
        });
    return EffectResult::kOk;
}
}
SKILL_EFFECT(2580,cleanse)
SKILL_EFFECT(2581,swap_lead)
CARRY_EFFECT(2582,ignore_pp)
SKILL_EFFECT(2583,feather)
SKILL_EFFECT(2585,guard)
SKILL_EFFECT(2586,pierce)
SKILL_EFFECT(2588,dawn)
SKILL_EFFECT(2589,convert)

namespace {
EffectResult star(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0];
    limited_skill::watch(ctx,s,2584,EventType::EVENT_DEATH,WatcherScope::ON_STAGE,1,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.actor!=s||e.target!=1-s)return false;
            for(int i=0;i<6;++i)if(b->seerRobot[s].elfPets[i].id==3291&&!b->is_vanished(s,i))return true;
            for(const auto& p:b->extra_spirits[s])
                if(p.source_effect_id==2584&&p.state!=ExtraSpiritState::VANISHED)return true;
            // monsters 3291 的系别 88。额外精灵与出战六槽分开。
            b->extra_spirits[s].push_back({88,ExtraSpiritState::ALIVE,2584,s,b->on_stage[s]});
            return true;
        });
    return EffectResult::kOk;
}
}
SKILL_EFFECT(2584,star)
