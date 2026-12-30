// effect_icon 2136, 1125, 2563. See scenarios 15501–15503, 15505.
#include "common.h"
#include "../swarm66F_marks.h"
#include "../add08_common.h"
namespace {
using C=BattleContext;
using A=const SoulNodeArgs&;
using R=EffectResult;
constexpr auto ok=R::kOk;
constexpr int age=6621365,first=6621366,initial=6611250,reflected=6611251;
bool active(C* c,A a,int mark){
    return c->on_stage[a.owner]==a.host_slot&&onstage_has_soul_mark(c,a.owner,mark);
}
R enterJi(C* c,A a){
    if(!active(c,a,2136))return ok;
    auto& p=c->getPet(a.owner);
    swarm66_marks::install(c);
    if(p.soulmark_storage.try_emplace(first,true).second)
        swarm66_marks::put_trace(c,a.opp);
    return ok;
}
R cap(C* c,const EffectArgs& a){
    int s=a.int_args[0];
    if(onstage_has_soul_mark(c,s,2136)){
        int& v=c->ws.preemptive_level[1-s];
        v=std::min(v,add08::arg(c,s,1));
    }
    return ok;
}
R roundJi(C* c,A a){
    if(!active(c,a,2136))return ok;
    auto& n=c->getPet(a.owner).on_stage_storage[age];
    n=any_int_or(n)+1;
    if(any_int_or(n)<=add08::arg(c,a.owner,0))add08::latePriority(c,a.owner,2136,cap);
    return ok;
}
R pierce(C* c,A a){
    if(active(c,a,2136)&&any_int_or(c->getPet(a.owner).on_stage_storage[age])<=add08::arg(c,a.owner,0))
        c->ws.boost_pierced[a.opp]=true;
    return ok;
}
R afterJi(C* c,A a){
    int s=a.owner,t=a.opp;
    if(!active(c,a,2136)||c->skill_use_seq[s]<=c->ws.skill_use_seq_round_start[s])return ok;
    int n=c->ws.preemptive_level[s]+c->ws.preemptive_level[t];
    auto& row=c->getPet(s).soulMark.args.owned_int_args;
    if(n<=row.at(2)){
        if(c->ws.round_taken_attack_damage[s]>0)
            c->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),0,0,2136,false,
                EffectScope::TEAM,row.at(7),2136);
        else for(int i=0;i<6;++i)g_core->stat_drop(c,t,i,row.at(3),s);
    }else if(n>=row.at(4)){
        if(c->ws.skill_type_view[s]==int(SkillType::Attribute))g_core->heal_amount(c,s,n*row.at(6));
        else g_core->deal_pink_damage(c,t,n*row.at(5),DamageKind::FIXED,s);
    }
    return ok;
}
R deadJi(C* c,A a){
    if(active(c,a,2136)&&c->getPet(a.owner).hp<=0){
        g_core->stat_boost_reversal(c,a.opp);
        c->plugin_storage[6621363+a.owner]=true;
    }
    return ok;
}
// First entry only. The opponent's ACTION_END runs in the opponent's bucket.
// A switch during the first two rounds does not restart that window.
R saveTitan(C* c,const EffectArgs& a){
    int s=a.int_args[0],t=1-s;
    if(!onstage_has_soul_mark(c,s,1125)||c->getPet(s).hp>0)return ok;
    const auto& p=c->getPet(s);
    if(c->roundCount>=any_int_or(p.soulmark_storage.at(initial))+add08::arg(c,s,0))return ok;
    g_core->reset_hp(c,s,100);
    c->grant_skill_invalid(s,t,c->on_stage[s],1125,SealKind::SEAL_ATTACK,add08::arg(c,s,1),0,false);
    g_core->break_round_effects(c,t);
    g_core->clear_stat_boosts_as(c,t,s);
    return ok;
}
R enterTitan(C* c,A a){
    int s=a.owner,t=a.opp;
    if(!active(c,a,1125))return ok;
    auto& p=c->getPet(s);
    if(p.soulmark_storage.try_emplace(initial,c->roundCount).second){
        for(State st:{State::BATTLE_FIRST_ACTION_END,State::BATTLE_SECOND_ACTION_END}){
            Effect fx(1125,0,t,-1,EffectArgs(std::vector<int>{s,t}),saveTitan);
            auto ce=std::make_unique<ContinuousEffect>(fx,st,t,-1,c->roundCount);
            ce->scope_=EffectScope::TEAM;
            c->register_soulmark_effect(st,t,std::move(ce));
        }
    }
    if(c->is_boss_challenge)return ok;
    // 2190[9] already installs the deterministic protection in pets_a.cpp.
    bool enhanced=false;
    for(auto& move:p.skills)for(auto& rec:move.rawEffectRecords)
        if(rec.effect_id==2190&&rec.args.size()==1&&rec.args[0]==9)enhanced=true;
    if(enhanced){
        add08::watch(c,s,1125,EventType::EVENT_ANOMALY_IMMUNED,[s](C* b,const BattleEvent& e){
            if(e.target==s)b->getPet(s).on_stage_storage[reflected]=b->roundCount;
        });
    }else{
        c->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),0,0,1125,false,
            EffectScope::ON_STAGE,0,1125,ImmunityTier::Modern,nullptr,
            [s](C* b,int){
                if(!roll_soul_percent(*b,1125,0,s,1-s,add08::arg(b,s,2)))return false;
                b->getPet(s).on_stage_storage[reflected]=b->roundCount;
                return true;
            });
        c->rule_center_.grant_reflect(s,c->on_stage[s],1125,s,0);
    }
    return ok;
}
R endTitan(C* c,A a){
    int s=a.owner;
    if(!active(c,a,1125)||any_int_or(c->getPet(s).on_stage_storage[reflected],-1)==c->roundCount)return ok;
    for(int i=0;i<6;++i)g_core->stat_drop(c,a.opp,i,add08::arg(c,s,3),s);
    return ok;
}
// 2563 compares the opponent's maximum HP against their whole party. Only
// attack, defense, special attack, special defense and speed are copied.
R mirror(C* c,A a){
    if(!active(c,a,2563))return ok;
    int s=a.owner,t=a.opp;
    int value=resolve_pet_max_hp(c->getPet(t));
    for(const auto& p:c->seerRobot[t].elfPets)if(resolve_pet_max_hp(p)>value)return ok;
    auto& self=c->getPet(s);
    for(int i=0;i<5;++i){
        self.on_stage_storage[6625630+i]=value-self.numericalBase.arr[i];
        self.on_stage_storage[6625640+i]=value-self.numericalProperties.arr[i];
        self.numericalBase.arr[i]=self.numericalProperties.arr[i]=value;
    }
    return ok;
}
void restore(C* c,int s){
    auto& p=c->getPet(s);
    for(int i=0;i<5;++i){
        p.numericalBase.arr[i]-=any_int_or(p.on_stage_storage[6625630+i]);
        p.numericalProperties.arr[i]-=any_int_or(p.on_stage_storage[6625640+i]);
        p.on_stage_storage.erase(6625630+i);
        p.on_stage_storage.erase(6625640+i);
    }
}
}
SOUL_MARK_HOOKS(2563,nullptr,&restore)
#define F_NODE(st,fn) SOUL_NODE(State::st,&fn,false,false,SoulScope::STAGE,true)
SOUL_PROGRAM(2136,{F_NODE(OPERATION_ENTER_EXIT_STAGE,enterJi),F_NODE(BATTLE_ROUND_START,roundJi),
    F_NODE(BATTLE_FIRST_BEFORE_SKILL_HIT,pierce),F_NODE(BATTLE_SECOND_BEFORE_SKILL_HIT,pierce),
    F_NODE(BATTLE_FIRST_AFTER_ACTION,afterJi),F_NODE(BATTLE_SECOND_AFTER_ACTION,afterJi),
    F_NODE(BATTLE_OLD_ROUND_END_2,deadJi)})
SOUL_PROGRAM(1125,{SOUL_NODE(State::OPERATION_ENTER_EXIT_STAGE,&enterTitan,false,false,SoulScope::STAGE,false),
    F_NODE(BATTLE_ROUND_END,endTitan)})
SOUL_PROGRAM(2563,{F_NODE(OPERATION_ENTER_EXIT_STAGE,mirror)})
#undef F_NODE
STATE_DISPLAY(6621360,"刻痕事件已启用","bool")
STATE_DISPLAY(6621361,"痕的补位异常 P0","bool")
STATE_DISPLAY(6621362,"痕的补位异常 P1","bool")
STATE_DISPLAY(6621363,"补位获得刻 P0","bool")
STATE_DISPLAY(6621364,"补位获得刻 P1","bool")
STATE_DISPLAY(6621365,"堕息本次登场回合数","int")
STATE_DISPLAY(6621366,"堕息已首次登场","bool")
STATE_DISPLAY(6611250,"泰坦首次登场轮","int")
STATE_DISPLAY(6611251,"泰坦弹控轮","int")
STATE_DISPLAY(6625630,"瑟尼瑟斯基础攻击变化","int")
STATE_DISPLAY(6625631,"瑟尼瑟斯基础特攻变化","int")
STATE_DISPLAY(6625632,"瑟尼瑟斯基础防御变化","int")
STATE_DISPLAY(6625633,"瑟尼瑟斯基础特防变化","int")
STATE_DISPLAY(6625634,"瑟尼瑟斯基础速度变化","int")
STATE_DISPLAY(6625640,"瑟尼瑟斯面板攻击变化","int")
STATE_DISPLAY(6625641,"瑟尼瑟斯面板特攻变化","int")
STATE_DISPLAY(6625642,"瑟尼瑟斯面板防御变化","int")
STATE_DISPLAY(6625643,"瑟尼瑟斯面板特防变化","int")
STATE_DISPLAY(6625644,"瑟尼瑟斯面板速度变化","int")
