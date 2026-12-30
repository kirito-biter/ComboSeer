// effect_info 2507 https://wiki.biligame.com/seer/精灵:4147
#include "common.h"
#include "../add13_moon.h"
namespace {
EffectResult lockMoons(BattleContext* c,const EffectArgs& a){
    using namespace moon13;
    int t=a.int_args[1];
    if(held(c,t,blood)&&held(c,t,cold))set(c,stopped,1);
    return EffectResult::kOk;
}
}
SKILL_EFFECT(2507,lockMoons)
