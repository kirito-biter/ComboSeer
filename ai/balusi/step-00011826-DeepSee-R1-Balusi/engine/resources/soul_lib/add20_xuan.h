#pragma once
// effect_icon 2144，effect_des 571、572。原有驱逐票保留在 zhenwu_2553.cpp。
#include "common.h"
#include "../xuan_public_pp.h"
#include <primitives/battle_primitives.h>
namespace add20_xuan {
using N=NumericalPropertyIndex;
constexpr int layers=571, lastGain=255301, until=572;
inline void emperor(BattleContext* c,int s,int rounds){
    auto& p=c->getPet(s);
    p.on_stage_storage[until]=c->roundCount+rounds;
    for(auto kind:{ImmunityType::DAMAGE,ImmunityType::PINK_DAMAGE})
        c->grant_immunity(s,kind,coverage_all(),0,rounds,0,true,EffectScope::ON_STAGE,0,572);
    c->ws.must_hit_grant[s]=true;

}
inline EffectResult first(BattleContext*,const SoulNodeArgs&);
inline EffectResult second(BattleContext*,const SoulNodeArgs&);
inline EffectResult other_side(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    if(c->roundChoice[1-s][0]!=1 /* SELECT_SKILL */)return EffectResult::kOk;
    if(c->getPet(s).soulMark.id!=2553||c->getPet(s).hp<=0)return EffectResult::kOk;
    SoulNodeArgs n;n.owner=s;n.opp=1-s;
    if(c->currentState==State::BATTLE_FIRST_BEFORE_SKILL_HIT)return first(c,n);
    if(!c->is_boss_challenge)return second(c,n);
    return EffectResult::kOk;
}
// 对手后备首次公开时开战节点已经过去。只补行动响应，不重加双防转化。
inline void arm(BattleContext* c,int s,int slot){
    constexpr int armed=255302;
    if(!c->seerRobot[s].elfPets[slot].soulmark_storage.emplace(armed,1).second)return;
    // 行动桶只跑出手方。对方先手或后手也触发，按当时在场者判断。
    // 2144「双方先出手时」在实际出招后、命中前判断原有零 PP。换入也能挡当次伤害。
    for(auto state:{State::BATTLE_FIRST_BEFORE_SKILL_HIT,State::BATTLE_SECOND_AFTER_ACTION}){
        Effect effect(2553,0,1-s,-1,EffectArgs(std::vector<int>{s,1-s}),other_side);
        auto node=std::make_unique<ContinuousEffect>(effect,state,1-s,-1,c->roundCount);
        node->source_id_=2553;node->scope_=EffectScope::TEAM;
        // 「双方后出手后」仍在行动后。被控、用药和换人不会进入用技命中前。
        c->passive_effects.register_effect(state,1-s,std::move(node),c->round_effect_valid_id[1-s]);
    }
    c->register_default_damage_effect(DamagePhase::BLOCK,s,DamageEffectCategory::BLOCK,
        [s](BattleContext* b,int){
            auto& d=b->resolvedDamage;
            if(d.defenderId==s&&d.skip_routine_block&&b->getPet(s).soulMark.id==2553&&
               b->getPet(s).on_stage_storage.count(until))d.final=0;
        },BattleCallbackCopy::Audited);
}

inline EffectResult open(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner,slot=c->find_mark_in_roster(s,2553);
    if(slot<0)return EffectResult::kOk;
    arm(c,s,slot);
    auto& p=c->seerRobot[s].elfPets[slot];
    auto& v=p.numericalBase;
    int bonus=(v[N::DEFENSE]+v[N::SPECIAL_DEFENSE])*15/100;
    for(auto k:{N::PHYSICAL_ATTACK,N::SPECIAL_ATTACK,N::DEFENSE,N::SPECIAL_DEFENSE,N::HP}){
        v[k]+=bonus;
        if(k!=N::HP)p.numericalProperties[k]+=bonus;
    }
    p.hp+=bonus;
    for(auto event:{EventType::EVENT_ANOMALY_ATTACH_LOW_CHANCE,EventType::EVENT_ANOMALY_ATTACH_MID_CHANCE})
        c->event_center_.register_watcher(event,s,c->roundCount,0,false,
            [s,slot](BattleContext* b,const BattleEvent& e){
                if(e.actor!=1-s||b->on_stage[s]!=slot||b->getPet(s).hp<=0)return;
                auto& st=b->getPet(s).soulmark_storage;
                if(any_int_or(st[lastGain],-1)==b->roundCount)return;
                st[lastGain]=b->roundCount;
                int old=any_int_or(st[layers]);
                if(old>=5)return;
                st[layers]=old+1;
                b->ws.damage_add_pct[s]+=20;
                b->ws.damage_reduce_add[s][0]+=20;
                if(old==4)emperor(b,s,1);
            },WatcherScope::TEAM,0,2553,BattleCallbackCopy::Audited);
    return EffectResult::kOk;
}
inline EffectResult start(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner;
    arm(c,s,c->on_stage[s]);
    auto& p=c->getPet(s);
    int n=any_int_or(p.soulmark_storage[layers]);
    c->ws.damage_add_pct[s]+=20*n;
    c->ws.damage_reduce_add[s][0]+=20*n;
    int left=any_int_or(p.on_stage_storage[until])-c->roundCount;
    if(n==5||left>0)emperor(c,s,std::max(1,left));
    else p.on_stage_storage.erase(until);
    for(int i=0;i<6;++i)if(c->ability_levels[s][i]>0)return EffectResult::kOk;
    c->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),0,0,0,false,EffectScope::TEAM,1,2553);
    c->grant_immunity(s,ImmunityType::INSTANT_KILL,coverage_all(),0,1,0,true,EffectScope::ON_STAGE,0,2553);
    return EffectResult::kOk;
}
inline EffectResult first(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner,t=1-s;
    auto& skills=c->getPet(t).skills;
    int low=-1;
    for(int i=0;i<5;++i)if(skills[i].id>0&&skills[i].pp>=0&&(low<0||skills[i].pp<skills[low].pp))low=i;
    if(low<0)return EffectResult::kOk;
    auto& pp=skills[low].pp;
    if(pp>0){
        --pp;
        c->event_center_.emit(BattleEvent{EventType::EVENT_PP_REDUCED,s,t,1,
            static_cast<int>(c->currentState),-1,false,low});
    }
    //
    // 只有出手前目标格已经没有 PP，才触发全恢复和八方真武帝。
    else if(pp==0){
        for(int i=0;i<5;++i)g_core->pp_restore_slot(c,s,c->on_stage[s],i);
        // 不改变最低槽扣点或本方回 PP。仅确定对面有空招才开免伤。
        if(xuan_public_pp::certain(c->getPet(t)))emperor(c,s,2);
    }
    return EffectResult::kOk;
}
inline EffectResult second(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner,t=1-s;
    int amount=(c->ws.getTempAbilityValue(s,N::DEFENSE)+c->ws.getTempAbilityValue(s,N::SPECIAL_DEFENSE))/4;
    int old=c->getPet(s).hp;
    g_core->heal_amount(c,s,amount);
    int gain=c->getPet(s).hp-old;
    if(gain<=0||c->getPet(t).hp<=0)return EffectResult::kOk;
    g_core->deal_pink_damage(c,t,gain,DamageKind::PERCENT_VALUE,s);
    // 2144「免疫百分比伤害」：护罩吸收、转真伤不算免疫（术语一）。
    const auto& hit=c->resolvedPink;
    if(hit.actor==s && hit.target==t && hit.final<=0 && hit.absorbed<=0 && hit.true_damage<=0){
        g_core->apply_anomaly(c,t,static_cast<int>(AbnormalStatusId::Petrify),-1,s);
        emperor(c,s,2);
    }
    return EffectResult::kOk;
}
}
