#include "common.h"
#include "../add16_orders.h"
namespace {
// 命中阶段记载本次技能的崩溃条款，行动结束后才实际执行，避免本招提前获得加伤。
template<int id> EffectResult remember(BattleContext* c,const EffectArgs& a){
    auto& p=c->getPet(a.int_args[0]);
    if(p.soulMark.id==2198)p.on_stage_storage[orders16::selected]=id;
    return EffectResult::kOk;
}
}
static EffectResult add16_2111(BattleContext* c,const EffectArgs& a){return remember<2111>(c,a);}
SKILL_EFFECT(2111,add16_2111)
static EffectResult add16_2112(BattleContext* c,const EffectArgs& a){return remember<2112>(c,a);}
SKILL_EFFECT(2112,add16_2112)
static EffectResult add16_2113(BattleContext* c,const EffectArgs& a){return remember<2113>(c,a);}
SKILL_EFFECT(2113,add16_2113)
static EffectResult add16_2114(BattleContext* c,const EffectArgs& a){return remember<2114>(c,a);}
SKILL_EFFECT(2114,add16_2114)
static EffectResult add16_2115(BattleContext* c,const EffectArgs& a){return remember<2115>(c,a);}
SKILL_EFFECT(2115,add16_2115)
