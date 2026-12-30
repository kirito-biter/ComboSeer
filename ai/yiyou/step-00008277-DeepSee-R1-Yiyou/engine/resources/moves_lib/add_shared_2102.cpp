// effect_info 2102。池取 effect_des kind=2 描述中标为弱化类的 icon。
#include "use_window.h"
namespace {
EffectResult randomWeak(BattleContext* c,const EffectArgs& a){
    auto v=a.int_args;
    if(executed_skill_this_round(c,v[0]) && c->roundCount>=v[5]){
        static const std::vector<int> pool{1,5,2,16,10,11,3,28,29,20,13,30,31,32,4,36,44};
        g_core->attach_random_anomalies(c,v[1],pool,v[4],v[3],v[0],ChanceSource::Skill);
    }
    return EffectResult::kOk;
}
EffectResult armWeak(BattleContext* c,const EffectArgs& a){
    auto* ctx=c;
    EFFECT_ARG_GUARD(a.int_count>=5,2102,a,"回合、概率、数量");
    auto v=a.int_args;
    int start=c->roundCount; // 313：本次使用后即可触发，后手也计入。
    for(auto st:{State::BATTLE_FIRST_AFTER_ACTION,State::BATTLE_SECOND_AFTER_ACTION})
        register_window_from_now(c,st,v[0],2102,v[2],{v[0],v[1],v[2],v[3],v[4],start},randomWeak);
    return EffectResult::kOk;
}
}
SKILL_EFFECT(2102,armWeak)
