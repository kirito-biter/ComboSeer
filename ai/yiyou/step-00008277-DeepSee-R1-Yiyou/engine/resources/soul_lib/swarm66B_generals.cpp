// 66B / effect_icon 2020、1578，effect_des 176、177。
//
#include "common.h"
#include <primitives/battle_primitives.h>

namespace {
using C=BattleContext;
using A=const EffectArgs&;
using R=EffectResult;
constexpr auto ok=R::kOk;
constexpr int courage=20200177, gained=20200201, six=20200202, failed=20200203;
constexpr int sweep=15780001, spent=15780002, drain=15780003;
STATE_DISPLAY(20200177,"龙胆","int")
STATE_DISPLAY(15780001,"横扫千军剩余次数","int")
STATE_DISPLAY(15780002,"横扫千军已触发","bool")

int count(C* c,int s,int sign){
    int n=0;
    for(int i=0;i<6;++i)n+=sign*c->ability_level(s,i)>0;
    return n;
}
bool abnormal(C* c,int s){
    for(int i=0;i<=kOfficialAbnormalStatusMaxId;++i)
        if(g_core->has_active_anomaly(c,s,i))return true;
    return false;
}
void protect(C* c,int s,int id,int turns){
    c->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),0,turns,id,true,
                      EffectScope::ON_STAGE,0,id);
}
R enter(C* c,A a){
    int s=resolve_owner_from_args(c,a);
    protect(c,s,2020,1);
    c->rule_center_.grant_hit_invalid(s,c->on_stage[s],2020,int(HitInvalidMode::kEffectsOnly),
        0,false,EffectScope::ON_STAGE,c->round_effect_valid_id[s],1,c->roundCount);
    return ok;
}
void perfect(C* c,int s){
    c->ws.skill_pp_cost_multiplier[s]=0;
    protect(c,s,176,1);
}
R ready(C* c,A a){
    int s=resolve_owner_from_args(c,a);
    auto& p=c->getPet(s);
    if(count(c,s,1)||count(c,s,-1)||abnormal(c,s))
        c->ws.preemptive_level[s]+=p.soulMark.args.owned_int_args.at(0);
    if(any_int_or(p.soulmark_storage[courage])==7)perfect(c,s);
    return ok;
}
R steal(C* c,A a){
    int s=resolve_owner_from_args(c,a),t=1-s;
    if(c->ws.skill_exec_result[s]!=SkillExecResult::HIT)return ok;
    auto& p=c->getPet(s);
    auto& m=p.on_stage_storage;
    const auto& row=p.soulMark.args.owned_int_args;
    int slots[]={0,1,2,3,4,5};
    const int n=any_int_or(m[six],-1)==c->roundCount?6:3;
    bool landed=false;
    for(int i=0;i<n;++i){
        if(n<6)std::swap(slots[i],slots[choose_soul_range(*c,2020,i,s,t,i,5)]);
        if(g_core->stat_drop(c,t,slots[i],1,s)==StatDropResult::SUCCESS){
            landed=true;
            g_core->stat_change(c,s,slots[i],1);
        }
    }
    if(!landed)m[failed]=c->roundCount;
    if(count(c,s,1)){
        auto& k=p.soulmark_storage[courage];
        int next=std::min(7,any_int_or(k)+1);
        k=next;
        m[gained]=c->roundCount;
        if(next==7)perfect(c,s);
    }
    int negative=count(c,s,-1);
    if(negative){
        g_core->deal_true_damage(c,t,negative*row.at(1),s);
        m[six]=c->roundCount+1;
    }
    if(abnormal(c,s))g_core->drain_hp(c,s,t,row.at(2));
    return ok;
}
R compensate(C* c,A a){
    int s=resolve_owner_from_args(c,a);
    if(any_int_or(c->getPet(s).on_stage_storage[failed],-1)==c->roundCount)
        for(int i=0;i<6;++i){
            int v=c->ability_level(s,i);
            if(v<0)g_core->stat_change(c,s,i,-2*v);
        }
    return ok;
}
R settle(C* c,A a){
    int s=resolve_owner_from_args(c,a),slot=resolve_subject_slot_from_args(a);
    if(slot<0)return ok;
    auto& p=c->seerRobot[s].elfPets[slot];
    auto& k=p.soulmark_storage[courage];
    if(p.hp<=0)k=0;
    else if(c->on_stage[s]!=slot)k=std::max(0,any_int_or(k)-1);
    else if(any_int_or(p.on_stage_storage[gained],-1)==c->roundCount)
        c->rule_center_.grant_immune(s,int(ImmunityType::ANOMALY),coverage_all(),0,2,
            c->roundCount+1,177,true,EffectScope::ON_STAGE,slot,0,177,int(ImmunityTier::Modern));
    return ok;
}

R luStart(C* c,A a){
    int s=resolve_owner_from_args(c,a);
    auto& p=c->getPet(s);
    auto& m=p.on_stage_storage;
    const auto& row=p.soulMark.args.owned_int_args;
    bool full=p.hp==resolve_pet_max_hp(p);
    m[drain]=full?0:row.at(1);
    if(full){
        protect(c,s,1578,1);
        c->grant_immunity(s,ImmunityType::STAT_DROP,coverage_all(),0,1,157802,true,EffectScope::ON_STAGE,0,1578);
        c->ws.must_crit[s]=true;
    }
    return ok;
}
R luOrder(C* c,A a){
    int s=resolve_owner_from_args(c,a);
    auto& p=c->getPet(s);
    if(any_int_or(p.on_stage_storage[sweep])>0){
        const auto& row=p.soulMark.args.owned_int_args;
        c->ws.preemptive_level[s]+=row.at(4);
        c->ws.damage_add_pct[s]+=row.at(5);
    }
    return ok;
}
R luAfter(C* c,A a){
    int s=resolve_owner_from_args(c,a);
    if(!c->ws.skill_used[s])return ok;
    auto& m=c->getPet(s).on_stage_storage;
    if(any_int_or(m[sweep])>0)m[sweep]=any_int_or(m[sweep])-1;
    if(c->ws.skill_exec_result[s]==SkillExecResult::HIT &&
       c->ws.skill_type_view[s]!=int(SkillType::Attribute) && c->resolvedDamage.attackerId==s){
        int n=c->resolvedDamage.final*any_int_or(m[drain])/100;
        if(n>0)g_core->heal_amount(c,s,n);
    }
    return ok;
}
R luEnd(C* c,A a){
    int s=resolve_owner_from_args(c,a);
    auto& p=c->getPet(s);
    const auto& row=p.soulMark.args.owned_int_args;
    if(p.hp>0 && p.hp*row.at(2)<resolve_pet_max_hp(p) && !p.soulmark_storage.count(spent)){
        p.soulmark_storage[spent]=true;
        g_core->dispel_active_anomalies(c,s);
        g_core->clear_stat_drops(c,s);
        p.on_stage_storage[sweep]=row.at(3);
    }
    return ok;
}
#define NODE66B(st,fn) SoulMarkNodeRef(State::st,fn,false,false,SoulScope::STAGE,true)
SOUL_PROGRAM(2020,{NODE66B(OPERATION_ENTER_EXIT_STAGE,enter),NODE66B(BATTLE_FIRST_MOVE_RIGHT,ready),
    NODE66B(BATTLE_FIRST_ON_SKILL_HIT,steal),NODE66B(BATTLE_SECOND_ON_SKILL_HIT,steal),
    NODE66B(BATTLE_ROUND_END,compensate),
    SoulMarkNodeRef(State::BATTLE_ROUND_REDUCTION_NEW_ROUND_END,settle,false,false,SoulScope::ROSTER,true)})
SOUL_PROGRAM(1578,{NODE66B(BATTLE_ROUND_START,luStart),NODE66B(BATTLE_FIRST_MOVE_RIGHT,luOrder),
    NODE66B(BATTLE_FIRST_AFTER_ACTION,luAfter),NODE66B(BATTLE_SECOND_AFTER_ACTION,luAfter),
    NODE66B(BATTLE_ROUND_END,luEnd)})
#undef NODE66B
}
