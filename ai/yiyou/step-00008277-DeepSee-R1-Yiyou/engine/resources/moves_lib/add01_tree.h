// 2190 参数11「浩域森罗」。词条306、536，技能22517与19461。
// 一方仅能有一个树海，按宿主槽定位临时体力，换人不会把体力转给队友。
#pragma once
#include "common.h"
#include "official_levels.h"
#include <primitives/battle_primitives.h>
namespace add01_tree {
constexpr int bonus_key=21901100;
constexpr int pending_key=21901110;
inline int bonus(BattleContext* c,int s) {
    return any_int_or(c->plugin_storage[bonus_key+s]);
}
inline void enter(BattleContext* c,int s,int slot) {
    if(c->on_stage[s]!=slot || bonus(c,s)>0) return;
    auto& owner=c->getPet(s);
    if(owner.hp<=0) return;
    auto& cap=owner.numericalBase[NumericalPropertyIndex::HP];
    const int extra=cap*21/100;
    c->plugin_storage[bonus_key+s]=extra;
    cap+=extra;
    g_core->heal_amount(c,s,extra);
}
inline EffectResult retaliate(BattleContext* c,const EffectArgs& a) {
    const int s=a.int_args[0],slot=a.int_args[1],enemy=1-s;
    auto& pending=c->plugin_storage[pending_key+s];
    if(bonus(c,s)<=0 || any_int_or(pending,-1)<0) return EffectResult::kOk;
    const int power=any_int_or(pending);
    pending=-1;
    if(power>0){
        if(c->on_stage[s]==slot) g_core->deal_true_damage(c,s,power,enemy);
        else g_core->deal_off_field_true_damage(c,s,slot,power,enemy,0);
    }
    for(int i=bonus(c,s)/210;i>0 && c->getPet(enemy).hp>0;--i) {
        g_core->stat_drop(c,enemy,official_levels::slot[3],2,s);
        g_core->stat_drop(c,enemy,official_levels::slot[4],1,s);
    }
    return EffectResult::kOk;
}
inline EffectResult finish(BattleContext* c,const EffectArgs& a) {
    const int s=a.int_args[0],slot=a.int_args[1],enemy=1-s,extra=bonus(c,s);
    if(extra<=0) return EffectResult::kOk;
    auto& p=c->seerRobot[s].elfPets[slot];
    if(c->on_stage[s]==slot) g_core->pp_restore(c,s,2,false);
    else for(auto& skill:p.skills) if(skill.pp>=0 && skill.pp<skill.maxPP)
        skill.pp=std::min(skill.maxPP,skill.pp+2);
    for(int i=extra/210;i>0 && c->getPet(s).hp>0 && c->getPet(enemy).hp>0;--i){
        g_core->heal_amount(c,s,choose_skill_range(*c,450,0,s,s,100,200));
        g_core->deal_pink_damage(c,enemy,choose_skill_range(*c,683,0,s,enemy,100,200),DamageKind::FIXED,s);
    }
    return EffectResult::kOk;
}
// 词条306「每回合结束后若临时体力上限中没有体力值则消失」，晚于「回合结束时」的结算。
inline EffectResult vanish(BattleContext* c,const EffectArgs& a) {
    const int s=a.int_args[0],slot=a.int_args[1],extra=bonus(c,s);
    if(extra<=0) return EffectResult::kOk;
    auto& p=c->seerRobot[s].elfPets[slot];
    auto& cap=p.numericalBase[NumericalPropertyIndex::HP];
    if(p.hp<=cap-extra) {
        cap=std::max(1,cap-extra);
        c->plugin_storage[bonus_key+s]=0;
    }
    return EffectResult::kOk;
}
inline void install(BattleContext* c,int s) {
    int slot=-1;
    for(int i=0;i<6;i++){
        const auto& p=c->seerRobot[s].elfPets[i];
        if(p.id!=3739) continue;
        for(const auto& sk:p.skills) for(const auto& rec:sk.rawEffectRecords)
            if(rec.effect_id==2190 && rec.args.size()==1 && rec.args.front()==11) slot=i;
    }
    if(slot<0) return;
    enter(c,s,slot);
    c->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,s,c->roundCount,0,false,
        [s,slot](BattleContext* b,const BattleEvent& e){if(e.actor==s) enter(b,s,slot);},WatcherScope::TEAM);
    c->event_center_.register_watcher(EventType::EVENT_TAKE_DAMAGE,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.target!=s || e.amount<=0 || e.damage_kind!=int(DamageKind::TRUE_DMG) || bonus(b,s)<=0) return;
            g_core->break_round_effects(b,1-s);
            g_core->clear_stat_boosts_as(b,1-s,s);
        },WatcherScope::TEAM);
    c->event_center_.register_watcher(EventType::EVENT_SKILL_USED,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.actor!=1-s || bonus(b,s)<=0) return;
            for(const auto& skill:b->getPet(e.actor).skills)
                if(skill.id==e.skill_id) b->plugin_storage[pending_key+s]=skill.power;
        },WatcherScope::TEAM);
    constexpr auto end=State::BATTLE_ROUND_REDUCTION_NEW_ROUND_END,after=State::BATTLE_OLD_ROUND_END_2;
    for(auto st:{State::BATTLE_FIRST_AFTER_ACTION_END,State::BATTLE_SECOND_AFTER_ACTION_END,end,after}){
        Effect e(2190,0,s,-1,EffectArgs(std::vector<int>{s,slot}),st==end?finish:st==after?vanish:retaliate);
        const int acting=st==end||st==after?s:1-s;
        auto ce=std::make_unique<ContinuousEffect>(e,st,acting,-1,c->roundCount);
        ce->source_id_=2190;
        ce->scope_=EffectScope::TEAM;
        c->register_skill_effect(st,acting,std::move(ce));
    }
}
STATE_DISPLAY(21901100,"苍茫树海临时上限 P0","int")
STATE_DISPLAY(21901101,"苍茫树海临时上限 P1","int")
STATE_DISPLAY(21901110,"苍茫树海待结算威力 P0","int")
STATE_DISPLAY(21901111,"苍茫树海待结算威力 P1","int")
}
