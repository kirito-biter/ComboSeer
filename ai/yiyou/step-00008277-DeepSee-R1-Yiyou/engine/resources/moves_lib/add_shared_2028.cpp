// effect_info 2028，选择期路由同 2000。天敌方向与 610 相反。
#include "common.h"
namespace {
EffectResult predatorHit(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    if(is_predator(c,1-s))c->ws.must_hit_grant[s]=true;
    return EffectResult::kOk;
}
}
SKILL_EFFECT(2028,predatorHit)
