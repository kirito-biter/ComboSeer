#pragma once
#include "limited_skill.h"
#include <effects/duel_defeat.h>

// 时点一览509。确认本次击败只登记一次性回调，等阵亡方完成断回合再授予。
// 1090为“回合内”，2012/2013为“下回合”，原有施放方与窗口口径不变。
namespace late_defeat_seal {
inline EffectResult grant(BattleContext* c,const EffectArgs& a) {
    const auto* p=a.int_args;
    const int s=p[0],effect=p[1];
    if(c->roundCount!=p[3] || c->getPet(s).hp<=0) return EffectResult::kOk;
    if(effect==1090) {
        limited_skill::nullify_attack(c,s,effect,p[2]);
    } else {
        const bool attack=effect==2012;
        c->grant_skill_invalid(s,1-s,-1,effect,attack?SealKind::SEAL_ATTACK:SealKind::SEAL_ATTRIBUTE,
                               0,1,false, /* 116B：2012 封攻不能穿，2013 原来即不可穿 */EffectScope::ON_STAGE,EffectWindowKind::NextRounds);
    }
    return EffectResult::kOk;
}

inline void arm(BattleContext* c,int s,int effect,int rounds=1) {
    limited_skill::watch(c,s,effect,EventType::EVENT_OPPONENT_DEFEATED,WatcherScope::ON_STAGE,1,
        [s,effect,rounds](BattleContext* b,const BattleEvent& ev) {
            if(ev.actor!=s || ev.target!=1-s || ev.slot!=b->on_stage[1-s])return false;
            if(duel_defeat::lost_duel(b,s,b->on_stage[s]))return true;
            constexpr auto phase=State::BATTLE_AFTER_DEFEATING_OPPONENT;
            Effect e(effect,0,s,-1,EffectArgs(std::vector<int>{s,effect,rounds,b->roundCount}),grant);
            auto once=std::make_unique<ContinuousEffect>(e,phase,s,-1,b->roundCount);
            once->source_id_=effect;
            once->scope_=EffectScope::ON_STAGE;
            once->once_=true;
            b->passive_effects.register_effect(phase,s,std::move(once),b->round_effect_valid_id[s]);
            return true;
        });
}
}
