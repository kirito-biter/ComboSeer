#pragma once
// effect_des 227/228. Marks belong to the pet. The watchers outlive their
// originator, so a benched bearer can still spend its own mark on return.
#include <entities/mark.h>
#include <primitives/battle_primitives.h>
namespace swarm66_marks {
constexpr int cut=227, trace=228;
inline void arm_trace(BattleContext* c,int side){
    c->rule_center_.grant_seal(side,c->on_stage[side],trace,side,SealKind::SEAL_ATTACK,
        1,0,false,EffectScope::ON_STAGE,
        [](BattleContext* b,int user,int power,bool attr){
            auto& marks=b->getPet(user).marks;
            if(attr || power!=0 || !has_mark(marks,trace))return false;
            remove_mark(marks,trace);
            return true;
        });
}
inline void put_trace(BattleContext* c,int s){
    add_mark(c->getPet(s).marks,trace,"痕",1);
    arm_trace(c,s);
}
inline EffectResult spend(BattleContext* c,const EffectArgs& args){
    int s=args.int_args[0],t=1-s;
    auto& marks=c->getPet(s).marks;
    if(!has_mark(marks,cut))return EffectResult::kOk;
    remove_mark(marks,cut);
    if(has_mark(c->getPet(t).marks,trace))
        c->grant_skill_invalid(s,t,c->on_stage[s],cut,SealKind::SEAL_ATTACK,1,0,true);
    else if(c->getPet(t).hp>0)put_trace(c,t);
    return EffectResult::kOk;
}
inline void install(BattleContext* c){
    if(!c->plugin_storage.try_emplace(6621360,true).second)return;
    for(int s:{0,1}){
        auto listen=[&](EventType type,auto fn){
            c->event_center_.register_watcher(type,s,c->roundCount,0,false,fn,
                WatcherScope::TEAM,0,2136,BattleCallbackCopy::Audited);
        };
        listen(EventType::EVENT_SKILL_USED,[s](BattleContext* b,const BattleEvent& e){
            if(e.actor!=s||e.used_attribute||!has_mark(b->getPet(s).marks,cut))return;
            auto st=b->is_second_mover(s)?State::BATTLE_SECOND_AFTER_ACTION:State::BATTLE_FIRST_AFTER_ACTION;
            Effect fx(cut,0,s,1,EffectArgs(std::vector<int>{s}),spend);
            auto ce=std::make_unique<ContinuousEffect>(fx,st,s,1,b->roundCount);
            ce->once_=true;
            b->register_soulmark_effect(st,s,std::move(ce));
        });
        listen(EventType::EVENT_DEATH,[s](BattleContext* b,const BattleEvent& e){
            if(e.target!=s || e.slot<0)return;
            auto& p=b->seerRobot[s].elfPets[e.slot];
            if(!has_mark(p.marks,trace))return;
            remove_mark(p.marks,trace);
            b->plugin_storage[6621361+s]=true;
        });
        listen(EventType::EVENT_ENTER_STAGE,[s](BattleContext* b,const BattleEvent& e){
            if(e.actor!=s)return;
            auto& marks=b->getPet(s).marks;
            if(has_mark(marks,trace))arm_trace(b,s);
            if(b->plugin_storage.erase(6621363+s))add_mark(marks,cut,"刻",1);
            if(b->plugin_storage.erase(6621361+s)){
                const int status=g_core->choose_legacy_range(b,int(AbnormalStatusId::Fear),
                    int(AbnormalStatusId::Fatigue),chance_site(ChanceSiteKind::SoulMark,2136,0,1-s,s),
                    ChanceSingleton::ConsumeDraw);
                g_core->apply_anomaly(b,s,status,random_anomaly_duration(),1-s);
            }
        });
    }
}
} // namespace swarm66_marks
