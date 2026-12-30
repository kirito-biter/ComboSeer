// effect_icon 2513，effect_des 523。记录按薇尔诗所在槽保存。
#pragma once
#include "../add09_viers.h"
namespace viers09 {
inline bool relative(const BattleContext* c,int s,int distance,bool alive){
    // 相邻、隔位、首末位都按未消逝的阵容数，阵亡仍占位（Fight Lab 薇尔诗 S2–S10）。
    const int pos=c->effective_pos(s,c->on_stage[s]);
    for(int at:{pos-distance,pos+distance}){
        const int i=pos<0?-1:c->slot_at_effective_pos(s,at);
        if(i>=0 && (c->seerRobot[s].elfPets[i].hp>0)==alive)return true;
    }
    return false;
}
inline bool edge(const BattleContext* c,int s,bool last,bool alive){
    const int i=c->slot_at_effective_pos(s,last?c->effective_size(s)-1:0);
    return i>=0 && (c->seerRobot[s].elfPets[i].hp>0)==alive;
}
// 相邻死免弱、隔位死免控：登场就有，邻位随时生死随时变。
inline void guard(BattleContext* c,int s){
    c->grant_immunity(s,ImmunityType::STAT_DROP,coverage_all(),0,0,2513092,false,EffectScope::ON_STAGE,0,2513,
        ImmunityTier::Modern,[s](const BattleContext* b,int){return relative(b,s,1,false);});
    c->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),0,0,2513093,true,EffectScope::ON_STAGE,0,2513,
        ImmunityTier::Ancient,[s](const BattleContext* b,int){return relative(b,s,2,false);});
}
// 受到技能伤害后回 1/3，溢出部分的 26% 打真伤。
inline void rebound(BattleContext* b,int s){
    auto& me=b->getPet(s);
    if(me.hp<=0 || !relative(b,s,1,true))return;
    int max=resolve_pet_max_hp(me),overflow=me.hp+max/3-max;
    g_core->heal_amount(b,s,max/3);
    if(overflow>0 && me.hp==max)g_core->deal_true_damage(b,1-s,overflow*26/100,s);
}
inline void team(BattleContext* c,int s,int slot){
    c->event_center_.register_watcher(EventType::EVENT_TAKE_DAMAGE,s,c->roundCount,0,false,
        [s,slot](BattleContext* b,const BattleEvent& e){
            auto& h=history(b,s,slot);
            if(e.amount<=0)return;
            if(e.damage_kind==int(DamageKind::TRUE_DMG))h.truth=b->roundCount;
            if(e.target!=s || slot!=b->on_stage[s] || e.actor!=1-s)return;
            if(e.damage_kind==int(DamageKind::NORMAL)){
                h.hit=b->roundCount;
                h.attack=b->ws.battle_attrs[1-s][b->ws.skill_type_view[1-s]==1?
                    NumericalPropertyIndex::SPECIAL_ATTACK:NumericalPropertyIndex::PHYSICAL_ATTACK];
                // 红伤要大于 1，等对手这次行动后再结算。
                if(e.amount<=1)return;
                const bool first=e.state==int(State::BATTLE_FIRST_ATTACK_DAMAGE);
                if(!first && e.state!=int(State::BATTLE_SECOND_ATTACK_DAMAGE))return;
                const State when=first?State::BATTLE_FIRST_AFTER_ACTION:State::BATTLE_SECOND_AFTER_ACTION;
                Effect effect(2513,0,1-s,-1,EffectArgs({s,b->watcher_valid_id[s]}),[](BattleContext* x,const EffectArgs& a){
                    if(x->watcher_valid_id[a.int_args[0]]==a.int_args[1])rebound(x,a.int_args[0]);
                    return EffectResult::kOk;
                });
                auto node=std::make_unique<ContinuousEffect>(effect,when,1-s,1,b->roundCount);
                node->source_id_=2513;node->scope_=EffectScope::TEAM;node->once_=true;
                b->register_soulmark_effect(when,1-s,std::move(node));
            }else if(e.damage_kind==int(DamageKind::ATTRIBUTE))rebound(b,s);
        },WatcherScope::TEAM);
    c->event_center_.register_watcher(EventType::EVENT_DEATH,s,c->roundCount,0,false,
        [s,slot](BattleContext* b,const BattleEvent& e){
            if(e.target!=s || e.slot!=slot)return;
            auto& h=history(b,s,slot);
            for(int i=0;i<6;i++)if(b->seerRobot[s].elfPets[i].hp>0){
                h.gold[i]=true;
                b->settlement_treated_alive[s][slot]=true;
            }
        },WatcherScope::TEAM);
    c->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,s,c->roundCount,0,false,
        [s,slot](BattleContext* b,const BattleEvent& e){
            if(e.actor!=s)return;
            auto& g=history(b,s,slot).gold;
            if(!g[b->on_stage[s]])return;
            g[b->on_stage[s]]=false;
            b->settlement_treated_alive[s][slot]=std::any_of(g.begin(),g.end(),[](bool x){return x;});
            bool broken=g_core->break_round_effects(b,1-s)==BreakResult::SUCCESS;
            if(g_core->clear_stat_boosts_as(b,1-s,s)>0 || broken){
                // 死亡补位发生在旧轮尾。以接替者第一次可行动的回合为起点。
                const int start=b->roundCount+(e.switch_cause==int(SwitchCause::DEATH));
                b->rule_center_.grant_immune(s,int(ImmunityType::ANOMALY),coverage_all(),0,
                    1,start,2513523,false,EffectScope::ON_STAGE,b->on_stage[s],0,523);
            }
        },WatcherScope::TEAM);
}
inline EffectResult enter(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    auto& h=current(c,s);
    h.immune=-1; h.pending=false;
    guard(c,s);
    if(relative(c,s,2,true))
        for(int side:{s,1-s})
            c->grant_immunity(side,ImmunityType::ANOMALY,coverage_all(),0,0,
                              2513091,false,EffectScope::ON_STAGE,1,2513,ImmunityTier::Ancient);
    c->event_center_.register_watcher(EventType::EVENT_ANOMALY_IMMUNED,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            auto& rec=current(b,s);
            if(e.target==s && rec.immune<0 && relative(b,s,2,true))rec.immune=e.amount;
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2513);
    c->event_center_.register_watcher(EventType::EVENT_PP_REDUCED,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.target==s && e.amount>0 && !e.blocked && e.slot>=0 && e.slot<5 &&
               b->getPet(s).skills[e.slot].pp==0)current(b,s).zero=b->roundCount;
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2513);
    c->event_center_.register_watcher(EventType::EVENT_SKILL_USED,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.actor!=1-s)return;
            auto& r=current(b,s);
            if(edge(b,s,true,true))g_core->pp_restore(b,s,1,false);
            r.pending=true;
            for(int i=0;i<5;i++)r.stock[i]=b->getPet(s).skills[i].pp;
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2513);
    c->register_pink_damage_effect(PinkDamagePhase::IMMUNE,s,[](BattleContext* b,int side){
        auto& d=b->resolvedPink;
        if(d.target==side && edge(b,side,d.tier==PinkDamageTier::FIXED,false))d.final=0;
    });
    return EffectResult::kOk;
}
inline EffectResult attack(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    // 薇尔诗 S7：按攻击时全队已损体力加算，包括本回合先手方造成的伤害。
    if (!edge(c,s,false,true)) return EffectResult::kOk;
    int cap=0, hp=0;
    for (const auto& p:c->seerRobot[s].elfPets) {
        if (p.id<=0) continue;
        cap+=resolve_pet_max_hp(p);
        hp+=p.hp;
    }
    if (cap>0) c->ws.damage_add_pct[s]+=(cap-hp)*100/cap;
    return EffectResult::kOk;
}
inline EffectResult end(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    auto& r=current(c,s);
    if(r.pending)for(int i=0;i<5;i++){
        // 旧效果 39 直接扣 PP，没有 PP_REDUCED。排除本人使用最后一点。
        if(r.stock[i]>0 && c->getPet(s).skills[i].pp==0 &&
           (r.stock[i]>1 || c->roundChoice[s][1]!=i))r.zero=c->roundCount;
    }
    r.pending=false;
    return EffectResult::kOk;
}
}
