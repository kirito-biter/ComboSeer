#include "common.h"
#include "limited_skill.h"
#include "../add16_yue.h"
namespace {
using namespace yue16;
EffectResult flowers(BattleContext* c,const EffectArgs& a) {
    for(int k:{shield,hood}) open(c,a.int_args[0],k);
    return EffectResult::kOk;
}
EffectResult xiao(BattleContext* c,const EffectArgs& a) {
    int s=a.int_args[0];
    if(has(c,s,shield)) amp_extra(c,s,100);
    return EffectResult::kOk;
}
EffectResult xiang(BattleContext* c,const EffectArgs& a) {
    int s=a.int_args[0];
    if(has(c,s,hood)) g_core->deal_pink_damage(c,1-s,max_hp_of(c,s)/a.int_args[2],DamageKind::PERCENT_VALUE,s);
    return EffectResult::kOk;
}
EffectResult sacrifice(BattleContext* c,const EffectArgs& a) {
    int s=a.int_args[0];
    // 1979 消耗自身全部体力，不能触发希望之花的秒杀响应。
    c->getPet(s).hp=0;
    g_core->defeat_pet(c,s,c->on_stage[s],s,DefeatCause::HP_CONSUME);
    bool hp=g_core->break_round_effects(c,1-s)==BreakResult::SUCCESS;
    bool pp=g_core->clear_stat_boosts_as(c,1-s,s)>0;
    if(hp||pp) limited_skill::watch(c,s,1979,EventType::EVENT_ENTER_STAGE,WatcherScope::TEAM,0,
        [s,hp,pp](BattleContext* b,const BattleEvent& e){
            if(e.actor!=s) return false;
            if(hp) g_core->heal_amount(b,s,max_hp_of(b,s));
            if(pp) for(int i=0;i<5;++i) g_core->pp_restore_slot(b,s,b->on_stage[s],i);
            return true;
        });
    return EffectResult::kOk;
}
}
SKILL_EFFECT(1973,flowers)
SKILL_EFFECT(1976,xiao)
SKILL_EFFECT(1977,xiang)
SKILL_EFFECT(1979,sacrifice)
