#pragma once
#include <fsm/battleContext.h>

// 时点一览438–443。两边的1631等通用结算都结束后，在扣减前按房主、挑战方执行。
// 只排本轮一次，不产生一项可被消除的额外回合效果。保留宿主离场作废的语义。
namespace before_countdown {
inline void enqueue(BattleContext* c,int s,int source,EffectFn run) {
    constexpr State when=State::BATTLE_OLD_ROUND_END_1;
    Effect fx(source,0,s,-1,EffectArgs(std::vector<int>{s,c->on_stage[s]}),run);
    auto once=std::make_unique<ContinuousEffect>(fx,when,s,-1,c->roundCount);
    once->once_=true;
    once->scope_=EffectScope::ON_STAGE;
    once->source_id_=source;
    c->passive_effects.register_effect(when,s,std::move(once),c->round_effect_valid_id[s]);
}
}
