#pragma once
//
// 伤害倍率独立于本次暴击、增伤与减伤。在锁伤之后、挡伤之前改写。
#include "common.h"
#include "../add05_rules.h"
#include <numerical-calculation/calculation.h>
namespace counter66 {
inline int received(BattleContext* c,int s) {
    const int slot=c->on_stage[s];
    const auto& hit=c->last_landed_hit[s][slot];
    // 常规读攻击实扣，避免把属性伤害、粉伤算入。免死回满会抵消净掉血。
    int taken=c->ws.round_taken_attack_damage[s];
    if(hit.skill_damage_round==c->roundCount && hit.kind==int(DamageKind::NORMAL))
        taken=std::max(taken,hit.round_skill_damage-c->ws.shield_damage_absorbed[s][slot]);
    return taken;
}
inline void arm(BattleContext* c,int s,int n){
    c->register_damage_effect(DamagePhase::COUNTER_REWRITE,s,DamageEffectCategory::DETECT,
        [s,n,r=c->roundCount](BattleContext* b,int) mutable {
            auto& d=b->resolvedDamage;
            if(d.isRed&&d.attackerId==s&&b->roundCount==r){d.final=n;r=-1;}
        },EffectScope::ON_STAGE,BattleCallbackCopy::Audited);
}
}
