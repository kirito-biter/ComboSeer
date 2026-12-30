// effect_icon 2079 / effect_des 497。比较当次技能与第五的克制，严格大于。
#include "pets_a_stage.h"
#include "../add03_dust.h"
namespace {
using Node=const SoulNodeArgs&;
using namespace add03_dust;
struct Sand { int last=-1,changed=-1,high=-1,low=-1; };
Sand& sand(BattleContext* c,int s){
    auto& a=c->getPet(s).on_stage_storage[2500];
    if(!a.has_value())a=Sand{};
    return std::any_cast<Sand&>(a);
}
double fifth(BattleContext* c,int s,int t){
    //
    const auto& move=c->getPet(s).skills[4];
    if(move.type==SkillType::Attribute)return 0;
    return g_core->restraint_multiplier(move.element,c->getPet(t).elementalAttributes.data());
}
EffectResult enter(BattleContext* c,Node a){
    int s=a.owner;
    give(c,s,2439,1);
    c->event_center_.register_watcher(EventType::EVENT_SKILL_USED,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& ev){
            if(ev.actor!=1-s)return;
            auto& x=sand(b,s);
            int type=b->ws.skill_type_view[1-s];
            if(x.last==type)b->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),0,0,0,
                                                false,EffectScope::ON_STAGE,1,2500);
            else if(x.last>=0)x.changed=b->roundCount;
            x.last=type;
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2500);
    c->register_damage_effect(DamagePhase::CAP,s,DamageEffectCategory::MITIGATE,
        [](BattleContext* b,int side){
            auto& d=b->resolvedDamage;
            int t=1-side;
            if(d.defenderId!=side || !d.isRed || sand(b,side).high!=b->roundCount ||
               b->ws.attack_credential[t].ignore_damage_limit)return;
            double r=b->ws.restraint_view[t];
            if(r<0)r=g_core->restraint_multiplier(b->ws.skill_element_view[t],
                                                  b->getPet(side).elementalAttributes.data());
            bool stronger=r>fifth(b,t,side);
            int hp=resolve_pet_max_hp(b->getPet(side)),cap=hp/(stronger?4:2);
            if(d.final>cap){
                d.final=cap;
                if(stronger)g_core->heal_amount(b,side,hp/2);
            }
        });
    return EffectResult::kOk;
}
EffectResult start(BattleContext* c,Node a){
    int s=a.owner,delta=2*c->getPet(s).hp-resolve_pet_max_hp(c->getPet(s));
    if(delta>0)sand(c,s).high=c->roundCount;
    if(delta<0){
        sand(c,s).low=c->roundCount;
        if(ratio(c,s,1-s)>fifth(c,s,s))g_core->dispel_active_anomalies(c,s);
    }
    return EffectResult::kOk;
}
EffectResult priority_low(BattleContext* c,Node a){
    if(sand(c,a.owner).low==c->roundCount)c->ws.preemptive_level[a.owner]+=2;
    return EffectResult::kOk;
}
EffectResult end_stage(BattleContext* c,Node a){
    if(sand(c,a.owner).changed==c->roundCount)give(c,a.owner,2439,1);
    return EffectResult::kOk;
}
SOUL_PROGRAM(2500,{
    SOUL_NODE(State::OPERATION_ENTER_EXIT_STAGE,&pets_a::on_stage<enter>,false,false,SoulScope::STAGE,true),
    SOUL_NODE(State::BATTLE_ROUND_START,&pets_a::on_stage<start>),
    SOUL_NODE(State::BATTLE_FIRST_MOVE_RIGHT,&pets_a::on_stage<priority_low>),
    SOUL_NODE(State::BATTLE_ROUND_END,&pets_a::on_stage<end_stage>)})
}
