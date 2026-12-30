// 2341 强化魂印，DES 471/472。减伤按单次实际差额，低档延迟到战斗阶段末。
#include "common.h"
#include "../add08_common.h"
namespace {
using namespace add08;
constexpr int debt=2341001, empty=2341002, used=2341003;
int read(ElfPet& p,int k){return any_int_or(p.on_stage_storage[k]);}
EffectResult entry(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);
    if(!onstage_has_soul_mark(c,s,2341)||c->on_stage[s]!=a.int_args[2])return EffectResult::kOk;
    watch(c,s,2341,EventType::EVENT_TAKE_DAMAGE,[s](BattleContext* b,const BattleEvent& e){
        if(onstage_has_soul_mark(b,s,2341)&&e.target==s&&e.damage_kind==int(DamageKind::TRUE_DMG)&&e.amount>0)change(b->getPet(s),471,arg(b,s,1));
    });
    watch(c,s,2341,EventType::EVENT_SKILL_USED,[s](BattleContext* b,const BattleEvent& e){
        if(e.actor==s&&!e.used_attribute){
            b->ws.boost_pierced[1-s]=true;
            b->getPet(s).on_stage_storage[used]=b->roundCount;
        }
    });
    // 术语七:9-11、78-79，冰魄篇 S1-1。属性直伤只走锁伤、挡伤子集。
    // 以系别区分属伤与穿普通挡伤的攻击，额外行动不吃技能减伤。
    auto reduce=[](BattleContext* b,int self){
        auto& d=b->resolvedDamage;
        if(!onstage_has_soul_mark(b,self,2341)||d.defenderId!=self||!d.isRed||
           d.final<=0||b->in_extra_action(d.attackerId))return;
        auto& p=b->getPet(self);
        int before=d.final;
        d.reduce_extra(arg(b,self,0));
        int saved=before-d.final;
        if(saved<200)p.on_stage_storage[debt]=read(p,debt)+saved;
        if(saved>200&&count(p,471))g_core->apply_anomaly(b,1-self,5,3,self);
    };
    c->register_damage_effect(DamagePhase::REDUCE_PCT,s,DamageEffectCategory::MITIGATE,reduce);
    c->register_damage_effect(DamagePhase::BLOCK,s,DamageEffectCategory::MITIGATE,
        [reduce](BattleContext* b,int self){
            const auto& elem=b->resolvedDamage.attribute_element;
            if(elem[0]||elem[1])reduce(b,self);
        });
    return EffectResult::kOk;
}
EffectResult priority(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],n=count(c->getPet(s),471);
    if(abnormal(c,s))n*=3;
    else if(!abnormal(c,1-s))return EffectResult::kOk;
    int& v=c->ws.preemptive_level[1-s];
    if(v>0&&v<=n)v=0;
    return EffectResult::kOk;
}
EffectResult start(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);
    if(!onstage_has_soul_mark(c,s,2341)||c->on_stage[s]!=a.int_args[2])return EffectResult::kOk;
    auto& p=c->getPet(s);
    p.on_stage_storage[debt]=0;
    p.on_stage_storage[used]=-1;
    p.on_stage_storage[empty]=int(!count(p,471));
    if(read(p,empty)){
        c->ws.boost_pierced[1-s]=true;
        for(auto& v:c->ws.view_levels[1-s])v=std::min(0,v);
    }
    latePriority(c,s,2341,priority);
    return EffectResult::kOk;
}
EffectResult after(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a),t=1-s;
    if(!onstage_has_soul_mark(c,s,2341)||c->on_stage[s]!=a.int_args[2])return EffectResult::kOk;
    auto& p=c->getPet(s);
    if(read(p,used)!=c->roundCount||c->getPet(t).hp<=0)return EffectResult::kOk;
    p.on_stage_storage[used]=-1;
    // 冰王篇 T19/T21 与 T41：无魄只解除互斥，仍须对手强化。
    if(!stat(c,t,1))return EffectResult::kOk;
    bool frozen=landed(g_core->apply_anomaly_checked(c,t,15,random_anomaly_duration(),s,100,ChanceSource::SoulMark));
    if(!frozen||read(p,empty))grantFrost(c,t,200);
    return EffectResult::kOk;
}
EffectResult end(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a),amount=read(c->getPet(s),debt);
    if(!onstage_has_soul_mark(c,s,2341)||c->on_stage[s]!=a.int_args[2])return EffectResult::kOk;
    if(amount>0)for(int t:{s,1-s})g_core->deal_true_damage(c,t,amount,s);
    return EffectResult::kOk;
}
}
SOUL_PROGRAM(2341,{
    SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,entry,false,false,SoulScope::STAGE,true),
    SoulMarkNodeRef(State::BATTLE_ROUND_START,start,false,false,SoulScope::STAGE,true),
    SoulMarkNodeRef(State::BATTLE_FIRST_AFTER_ACTION,after,false,false,SoulScope::STAGE,true),
    SoulMarkNodeRef(State::BATTLE_SECOND_AFTER_ACTION,after,false,false,SoulScope::STAGE,true),
    SoulMarkNodeRef(State::BATTLE_ROUND_END,end,false,false,SoulScope::STAGE,true)});
