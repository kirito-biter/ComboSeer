// effect_info 1376：以真实异常结果决定吸取。场景11201。
#include "common.h"
#include "limited_skill.h"
#include "add09_carrier.h"
namespace {
EffectResult shock(BattleContext* c,const EffectArgs& a){
    auto v=a.int_args;
    int s=v[0];
    if(c->roundCount<v[4]||!selected_skill_is_attack(c,s))
        return EffectResult::kOk;
    limited_skill::responded(c,s,1376);
    auto r=g_core->apply_anomaly_checked(c,1-s,v[2],random_anomaly_duration(),s,v[1],ChanceSource::Skill);
    if(!anomaly_triggered(r))
        g_core->drain_hp(c,s,1-s,v[3]);
    return EffectResult::kOk;
}
EffectResult thunder(BattleContext* c,const EffectArgs& a){
    auto v=a.int_args;
    limited_skill::otherwise(c, v[0], 1376, v[2], {v[5]},
        [](BattleContext* b, int owner, int foe, const int* p) {
            // 出了属性技算未触发；没出招的回合不结算。
            if (executed_skill_this_round(b, owner)) g_core->drain_hp(b, owner, foe, p[0]);
        });
    // 使用攻击技时，须早于本招命中后的断回合（如1539）。
    for(auto st:{State::BATTLE_FIRST_BEFORE_SKILL_HIT,State::BATTLE_SECOND_BEFORE_SKILL_HIT})
        register_round_effect(c,st,v[0],1376,v[2],{v[0],v[3],v[4],v[5],c->round_effect_start_round(v[0],v[2])},shock);
    return EffectResult::kOk;
}
}
SKILL_EFFECT(1376,thunder)
