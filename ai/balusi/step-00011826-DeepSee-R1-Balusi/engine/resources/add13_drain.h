#pragma once
#include "absorb.h"
// effect_des 323。插件 API 仅暴露分母式吸取，2140 / 2522 是变比例，走同一百分比伤害通道。
namespace add13 {
inline void drainPercent(BattleContext* c,int s,int amount){
    absorb_hp::take(c,s,1-s,amount,DamageKind::PERCENT_VALUE);
}
}
