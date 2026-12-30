// 2238。首发/换入各装一次锁伤；回合开始冻结门槛，行动结束才结算双方用技。
#include "common.h"
#include "../add08_common.h"
#include "../absorb.h"
namespace {
using namespace add08;
constexpr int drain=2238001,limit=2238002,used=2238003;
int value(BattleContext* c,int s,int key){return any_int_or(c->getPet(s).on_stage_storage[key]);}
EffectResult react(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],t=1-s;
    if(!onstage_has_soul_mark(c,s,2238)||c->watcher_valid_id[s]!=a.int_args[1]||c->getPet(s).hp<=0)return EffectResult::kOk;
    bool weak=stat(c,s,-1),ill=abnormal(c,s);
    int times=weak&&ill?2:1;
    if(weak&&!landed(g_core->apply_anomaly(c,t,4,random_anomaly_duration(),s)))
        g_core->heal_amount(c,s,arg(c,s,4)*times);
    if(ill&&!landed(g_core->apply_anomaly(c,t,16,random_anomaly_duration(),s))&&!c->anomaly_rounds_frozen[s]){
        for(int i=0;i<=kOfficialAbnormalStatusMaxId;++i){
            int left=g_core->get_abnormal_status_end_round(c,s,i)-c->roundCount;
            if(left>1)g_core->set_anomaly_rounds(c,s,i,std::max(1,left-arg(c,s,5)*times));
        }
    }
    return EffectResult::kOk;
}
EffectResult entry(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);
    if(!onstage_has_soul_mark(c,s,2238)||c->on_stage[s]!=a.int_args[2])return EffectResult::kOk;
    c->register_damage_effect(DamagePhase::CAP,s,DamageEffectCategory::MITIGATE,
        [](BattleContext* b,int side){
            auto& d=b->resolvedDamage;
            if(d.defenderId!=side||!d.isRed||b->ws.attack_credential[1-side].ignore_damage_limit)return;
            int n=value(b,side,limit);
            if(n>=0)d.final=std::min(d.final,n);
        });
    watch(c,s,2238,EventType::EVENT_SKILL_USED,[s](BattleContext* b,const BattleEvent& e){
        if(e.actor==s){
            b->getPet(s).on_stage_storage[used]=b->roundCount;
            return;
        }
        if(e.actor!=1-s)return;
        bool first=int(b->preemptive_right)==e.actor;
        State st=first?State::BATTLE_FIRST_AFTER_ACTION:State::BATTLE_SECOND_AFTER_ACTION;
        Effect effect(2238,0,e.actor,1,EffectArgs(std::vector<int>{s,b->watcher_valid_id[s]}),react);
        auto ce=std::make_unique<ContinuousEffect>(effect,st,e.actor,1,b->roundCount);
        ce->scope_=EffectScope::TEAM;
        b->passive_effects.register_effect(st,e.actor,std::move(ce),b->round_effect_valid_id[e.actor]);
    });
    return EffectResult::kOk;
}
EffectResult start(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a),t=1-s,n=0;
    if(!onstage_has_soul_mark(c,s,2238)||c->on_stage[s]!=a.int_args[2])return EffectResult::kOk;
    for(auto& sk:c->getPet(s).skills)if(sk.id>0&&sk.type!=SkillType::Attribute)n+=sk.power;
    auto& mem=c->getPet(s).on_stage_storage;
    mem[drain]=abnormal(c,t)?-1:n;
    mem[limit]=stat(c,t,-1)?-1:n;
    if(value(c,s,limit)>=0)g_core->stat_drop(c,t,4,arg(c,s,1),s);
    return EffectResult::kOk;
}
EffectResult speed(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);
    if(!onstage_has_soul_mark(c,s,2238)||c->on_stage[s]!=a.int_args[2])return EffectResult::kOk;
    if(value(c,s,drain)>=0)c->ws.preemptive_level[s]+=arg(c,s,0);
    return EffectResult::kOk;
}
EffectResult after(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a),n=value(c,s,drain);
    if(!onstage_has_soul_mark(c,s,2238)||c->on_stage[s]!=a.int_args[2])return EffectResult::kOk;
    if(n>0&&value(c,s,used)==c->roundCount&&c->getPet(1-s).hp>0){
        //
        absorb_hp::take(c,s,1-s,n,DamageKind::FIXED);
    }
    return EffectResult::kOk;
}
}
SOUL_PROGRAM(2238,{
    SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,entry,false,false,SoulScope::STAGE,true),
    SoulMarkNodeRef(State::BATTLE_ROUND_START,start,false,false,SoulScope::STAGE,true),
    SoulMarkNodeRef(State::BATTLE_FIRST_MOVE_RIGHT,speed,false,false,SoulScope::STAGE,true),
    SoulMarkNodeRef(State::BATTLE_FIRST_AFTER_ACTION,after,false,false,SoulScope::STAGE,true),
    SoulMarkNodeRef(State::BATTLE_SECOND_AFTER_ACTION,after,false,false,SoulScope::STAGE,true)});
