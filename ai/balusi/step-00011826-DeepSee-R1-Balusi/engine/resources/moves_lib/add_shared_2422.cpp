// effect_info 2422，38294/38437/38549。https://wiki.biligame.com/seer/精灵:4147
#include "common.h"
namespace {
EffectResult addShieldAttack(BattleContext* c,const EffectArgs& a){
    const int s=a.int_args[0];
    const int shield=c->getPet(s).shield_bank_.total();
    for(auto stat:{NumericalPropertyIndex::PHYSICAL_ATTACK,NumericalPropertyIndex::SPECIAL_ATTACK})
        c->ws.battle_attrs[s][stat]+=shield;
    return EffectResult::kOk;
}
}
SKILL_EFFECT(2422,addShieldAttack)
