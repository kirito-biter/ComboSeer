// effect_info 2055/2056。击败在伤害结算后判断。
#include "common.h"
#include "limited_skill.h"
#include "../add12_dragon.h"
namespace {
using namespace dragon12;
EffectResult purge(BattleContext* c,const EffectArgs& a){
    if(is_predator(c,a.int_args[0]))g_core->break_round_effects(c,1-a.int_args[0]);
    return EffectResult::kOk;
}
EffectResult abyss(BattleContext* c,const EffectArgs& a){
    const int s=a.int_args[0],t=1-s,from=c->on_stage[s],slot=c->on_stage[t];
    const int per=a.int_args[2],gain=a.int_args[3],round=c->roundCount;
    // 2056 击败才回复。17618/17619：御接管、灵神重生和玛洛迪斯重生均不算击败。
    limited_skill::watch(c,s,2056,EventType::EVENT_OPPONENT_DEFEATED,WatcherScope::ON_STAGE,1,
        [=](BattleContext* b,const BattleEvent& e){
            if(b->roundCount!=round||e.actor!=s||e.target!=t||e.slot!=slot||
               b->on_stage[s]!=from||b->getPet(s).hp<=0||b->seerRobot[t].elfPets[slot].hp>0)
                return false;
            g_core->heal_amount(b,s,max_hp_of(b,s)-b->getPet(s).hp);
            const int n=count(b,resentment+s);
            b->plugin_storage[hate+s]=std::min(50-n,count(b,hate+s)+n/per*gain);
            return true;
        });
    return EffectResult::kOk;
}
}
SKILL_EFFECT(2055,purge)
SKILL_EFFECT(2056,abyss)
