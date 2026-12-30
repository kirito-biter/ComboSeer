#include "common.h"
#include "../add16_orders.h"
#include "../absorb.h"
namespace {
using namespace orders16;
EffectResult enter(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    auto& p=c->getPet(s);
    p.soulmark_storage.try_emplace(orders,3);
    update(c,s);
    // 使用既有强制执行凭证，盔仍正常消耗；仅实际拦截才记崩溃。
    for(auto& sk:p.skills)sk.penetration_flags.force_execute=true;
    c->event_center_.register_watcher(EventType::EVENT_SKILL_ARMOR_RESOLVED,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.target==s&&e.blocked)b->getPet(s).on_stage_storage[forced]=true;
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2198);
    return EffectResult::kOk;
}
// 244：受击时即使没有发生崩溃，也可能已用尽链接。下一次点选前重算。
EffectResult refreshMenu(BattleContext* c,const EffectArgs& a){
    refreshPP(c,a.int_args[0]);
    return EffectResult::kOk;
}
EffectResult priority(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    auto& p=c->getPet(s);
    auto& w=c->ws;
    w.must_hit_grant[s]=true;
    if(p.soulmark_storage.contains(2113))++w.preemptive_level[s];
    if(grade(c,s)>0&&w.getTempAbilityValue(s,NumericalPropertyIndex::SPEED)>
        w.getTempAbilityValue(1-s,NumericalPropertyIndex::SPEED))++w.preemptive_level[s];
    w.damage_add_pct[s]+=any_int_or(p.soulmark_storage[broken])*40;
    return EffectResult::kOk;
}
EffectResult before(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],slot=c->executing_skill_slot(s);
    if(slot<0||slot>=5)return EffectResult::kOk;
    auto& p=c->getPet(s);
    auto& v=p.on_stage_storage;
    v.erase(selected);v.erase(forced);
    bool attr=p.skills[slot].type==SkillType::Attribute;
    // 强制执行凭证会直接跳过普通失明、失神判定。按原异常的必中分支
    // 在此判断本次是否真的需要强制执行，不改变异常自身的持续时间。
    if((!attr && g_core->has_active_anomaly(c,s,int(AbnormalStatusId::Blind)) &&
        !roll_soul_gate(*c,2198,0,s,s,1,2)) ||
       (attr && g_core->has_active_anomaly(c,s,int(AbnormalStatusId::Distraction)) &&
        roll_soul_gate(*c,2198,1,s,s,1,2)))v[forced]=true;
    if(c->rule_center_.consume_hit_invalid(1-s,attr,c->roundCount).has_value()||
       (!attr&&c->rule_center_.is_attack_nullified(s,c->roundCount))||
       (slot==4&&g_core->has_active_anomaly(c,s,30)))v[forced]=true;
    return EffectResult::kOk;
}
EffectResult attack(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],g=grade(c,s);
    auto& w=c->ws;
    if(g>=2){
        w.boost_pierced[1-s]=true;
        for(int j=0;j<5;++j)if(w.view_levels[s][j]<0)w.view_levels[s][j]=0;
    }
    if(g>=3){
        w.ignore_shield[s]=true;
        w.restraint_view[s]=std::max(1.,g_core->restraint_multiplier(w.skill_element_view[s],w.view_elementalAttributes[1-s]));
    }
    return EffectResult::kOk;
}
EffectResult after(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],slot=c->executing_skill_slot(s);
    if(slot<0||slot>=5||c->skill_use_seq[s]==c->ws.skill_use_seq_round_start[s])return EffectResult::kOk;
    auto& p=c->getPet(s);
    auto& v=p.on_stage_storage;
    int power=p.skills[slot].power,n=power;
    for(int j=0;j<2;++j)if(any_int_or(v[carry+2*j],-1)>=c->roundCount)n+=any_int_or(v[carry+2*j+1]);
    auto& foe=c->getPet(1-s);
    if(!absorb_hp::take(c,s,1-s,n,DamageKind::FIXED).lost&&n>0&&foe.hp>0)
        g_core->deal_true_damage(c,1-s,n,s);   // 「对手体力未减少时额外附加等量的真实伤害」
    if(foe.hp>0){
        int key=carry+2*(c->roundCount%2);
        v[key]=c->roundCount+2;v[key+1]=power;
    }
    if(v.contains(forced))collapse(c,s,slot,any_int_or(v[selected]));
    return EffectResult::kOk;
}
EffectResult last(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    auto& p=c->getPet(s);
    if(!c->in_extra_action(s)||!p.soulmark_storage.erase(final_order))return EffectResult::kOk;
    int n=0;
    for(int i=0;i<5;++i)n+=c->ws.getTempAbilityValue(s,static_cast<NumericalPropertyIndex>(i));
    int element[2]={116,0}; // 37114 水·次元
    g_core->vanish_spirit(c,s,c->on_stage[s],s);
    g_core->break_round_effects(c,1-s);g_core->clear_stat_boosts_as(c,1-s,s);
    g_core->deal_attribute_damage(c,1-s,n,element,s);
    return EffectResult::kOk;
}
}
SOUL_PROGRAM(2198,{SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,enter),
    SoulMarkNodeRef(State::BATTLE_OLD_ROUND_END_2,refreshMenu),
    SoulMarkNodeRef(State::BATTLE_FIRST_MOVE_RIGHT,priority),
    SoulMarkNodeRef(State::BATTLE_FIRST_BEFORE_SKILL_HIT,before),
    SoulMarkNodeRef(State::BATTLE_SECOND_BEFORE_SKILL_HIT,before),
    SoulMarkNodeRef(State::BATTLE_FIRST_SKILL_EFFECT,attack),
    SoulMarkNodeRef(State::BATTLE_SECOND_SKILL_EFFECT,attack),
    SoulMarkNodeRef(State::BATTLE_FIRST_AFTER_ACTION,after),
    SoulMarkNodeRef(State::BATTLE_SECOND_AFTER_ACTION,after),
    SoulMarkNodeRef(State::BATTLE_FIRST_EXTRA_ACTION,last),
    SoulMarkNodeRef(State::BATTLE_SECOND_EXTRA_ACTION,last)})
