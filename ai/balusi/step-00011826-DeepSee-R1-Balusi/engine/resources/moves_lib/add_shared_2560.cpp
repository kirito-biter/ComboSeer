// effect_info 2560。“回合内”与717同窗，先后手均含本招，免疫和抵抗同走回复。
#include "use_window.h"
#include "add09_carrier.h"
namespace {
EffectResult tick2560(BattleContext* c,const EffectArgs& a){
    auto v=a.int_args;
    if(c->roundCount<v[6] || !executed_skill_this_round(c,v[0]))return EffectResult::kOk;
    auto r=g_core->apply_anomaly_checked(c,v[1],v[4],random_anomaly_duration(),v[0],v[3],ChanceSource::Skill);
    if(!anomaly_triggered(r))
        g_core->heal_amount(c,v[0],max_hp_of(c,v[0])/v[5]);
    return EffectResult::kOk;
}
EffectResult arm2560(BattleContext* c,const EffectArgs& a){
    auto* ctx=c;
    EFFECT_ARG_GUARD(a.int_count>=6 && a.int_args[5]>0,2560,a,"回合、概率、异常、分母");
    std::vector<int> v(a.int_args,a.int_args+6);
    v.push_back(c->roundCount);
    for(auto st:{State::BATTLE_FIRST_AFTER_ACTION,State::BATTLE_SECOND_AFTER_ACTION})
        register_window_from_now(c,st,v[0],2560,v[2],v,tick2560);
    return EffectResult::kOk;
}
}
SKILL_EFFECT(2560,arm2560)
