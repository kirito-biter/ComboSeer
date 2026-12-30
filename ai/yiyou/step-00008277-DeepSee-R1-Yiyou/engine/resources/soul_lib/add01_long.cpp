// effect_icon 2315 / effect_des 442,443. 见 test/scenario/scenario_10100_add01_long.cpp
#include "pets_a_stage.h"
namespace {
constexpr int selections=23150100, previous=23150110, recover=23150120, nullified=23150130;
STATE_DISPLAY(23150100,"古咒选择次数 P0","int")
STATE_DISPLAY(23150101,"古咒选择次数 P1","int")
STATE_DISPLAY(23150110,"龙琰上轮体力 P0","int")
STATE_DISPLAY(23150111,"龙琰上轮体力 P1","int")
STATE_DISPLAY(23150120,"龙琰待恢复 P0","int")
STATE_DISPLAY(23150121,"龙琰待恢复 P1","int")
STATE_DISPLAY(23150130,"古咒属性技能命中失效的回合 P0","int")
STATE_DISPLAY(23150131,"古咒属性技能命中失效的回合 P1","int")
EffectResult enter(BattleContext* c,const SoulNodeArgs& a){
    const int s=a.owner;
    c->plugin_storage[selections+s]=0;
    c->plugin_storage.erase(previous+s);
    c->plugin_storage[recover+s]=0;
    c->event_center_.register_watcher(EventType::EVENT_SKILL_USED,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.actor!=s || !e.used_attribute) return;
            const bool odd=any_int_or(b->plugin_storage[selections+s])%2;
            if(odd) g_core->break_round_effects(b,1-s);
            else g_core->clear_stat_boosts_as(b,1-s,s);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2315);
    // 封属的「命中失效」只发拦截事件，不置 hit_invalid_detected，单独记下来。
    c->event_center_.register_watcher(EventType::EVENT_SKILL_ARMOR_RESOLVED,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.target==s && e.blocked) b->plugin_storage[nullified+s]=b->roundCount;
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2315);
    // 250 点属性伤害跟着命中效果走：未命中、被无效、命中失效都不打（Fight Lab 龙琰 S2）。
    c->event_center_.register_watcher(EventType::EVENT_HIT,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.actor!=s || b->ws.hit_invalid_detected[s]) return;
            const auto it=b->plugin_storage.find(nullified+s);
            if(it!=b->plugin_storage.end() && any_int_or(it->second)==b->roundCount) return;
            const int i=b->roundChoice[s][1];
            if(b->roundChoice[s][0]!=1 || i<0 || i>=5 || b->getPet(s).skills[i].type!=SkillType::Attribute) return;
            const bool odd=any_int_or(b->plugin_storage[selections+s])%2;
            const auto& row=b->getPet(s).soulMark.args.owned_int_args;
            //
            int type[2]={odd?15:19,0};
            g_core->deal_attribute_damage(b,1-s,row.at(odd?0:1),type,s);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2315);
    return EffectResult::kOk;
}
EffectResult start(BattleContext* c,const SoulNodeArgs& a){
    const int s=a.owner, hp=c->getPet(s).hp;
    auto& mem=c->plugin_storage;
    const int i=c->roundChoice[s][1];
    if(c->roundChoice[s][0]==1 && i>=0 && i<5 && c->getPet(s).skills[i].type==SkillType::Attribute)
        mem[selections+s]=any_int_or(mem[selections+s])+1;
    const bool ready=mem.contains(previous+s) && hp<=any_int_or(mem[previous+s]);
    mem[previous+s]=hp;
    mem[recover+s]=int(ready);
    if(ready) c->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),0,1,0,true,EffectScope::ON_STAGE,0,2315);
    return EffectResult::kOk;
}
EffectResult heal(BattleContext* c,const SoulNodeArgs& a){
    const int s=a.owner;
    if(any_int_or(c->plugin_storage[recover+s]) && c->getPet(s).hp>0)
        g_core->heal_amount(c,s,c->getPet(s).numericalBase[NumericalPropertyIndex::HP]/3);
    return EffectResult::kOk;
}
void pact(BattleContext* c,int s,int slot){
    const int bonus=c->seerRobot[s].elfPets[slot].soulMark.args.owned_int_args.at(2);
    for(auto& p:c->seerRobot[s].elfPets) if(p.id==4373){
        for(int i=0;i<6;i++){
            auto k=static_cast<NumericalPropertyIndex>(i);
            p.numericalProperties[k]+=bonus;
            p.numericalBase[k]+=bonus;
        }
        c->event_center_.register_watcher(EventType::EVENT_SKILL_USED,s,c->roundCount,0,false,
            [s](BattleContext* b,const BattleEvent& e){
                if(e.actor==s && !e.used_attribute && b->getPet(s).id==4373) b->ws.ignore_shield[s]=true;
            },WatcherScope::TEAM,0,2315);
    }
}
SOUL_PRE_BATTLE(2315,PreBattlePhase::STAT_MODIFY,pact)
SOUL_PROGRAM(2315,{
    SOUL_NODE(State::OPERATION_ENTER_EXIT_STAGE,&pets_a::on_stage<enter>,false,false,SoulScope::STAGE,true),
    SOUL_NODE(State::BATTLE_ROUND_START,&pets_a::on_stage<start>,false,false,SoulScope::STAGE,true),
    SOUL_NODE(State::BATTLE_OLD_ROUND_END_2,&pets_a::on_stage<heal>,false,false,SoulScope::STAGE,true)})
}
