// effect_icon 2098。预言跟随命中目标，凯旋跨下场。见 11503。
#include "common.h"
namespace {
constexpr int setback=209801,confuse=209802,triumph=209803,clean=209804,fast=209805,victim=209806;
void erasePredictions(BattleContext* c,int s){
    for(auto& p:c->seerRobot[1-s].elfPets){
        remove_mark(p.marks,setback);remove_mark(p.marks,confuse);
    }
}
EffectResult after(BattleContext* c,const EffectArgs& a){
    int f=a.int_args[0];
    if(c->on_stage[f]!=a.int_args[1])return EffectResult::kOk;
    if(a.int_args[2]){
        g_core->apply_anomaly(c,f,10,3,1-f);
    }else{
        c->ws.view_elementalAttributes[f][0]=a.int_args[3];
        c->ws.view_elementalAttributes[f][1]=a.int_args[4];
        g_core->deal_true_damage(c,f,150,1-f);
    }
    return EffectResult::kOk;
}
EffectResult entry(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner,f=1-s;
    auto& p=c->getPet(s);
    auto& q=c->getPet(f);
    p.on_stage_storage[victim]=c->on_stage[f];
    add_mark(q.marks,setback,"挫折预言",1);
    add_mark(q.marks,confuse,"迷失预言",1);
    c->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,s,c->roundCount,0,false,
        [s,f](BattleContext* b,const BattleEvent& e){
            if(e.actor!=f||b->prev_on_stage_slot[f]<0)return;
            auto& old=b->seerRobot[f].elfPets[b->prev_on_stage_slot[f]];
            remove_mark(old.marks,setback);
            remove_mark(old.marks,confuse);
            if(any_int_or(b->getPet(s).on_stage_storage[victim],-1)==b->prev_on_stage_slot[f])
                b->getPet(s).on_stage_storage[victim]=-1;
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2098,BattleCallbackCopy::Audited);
    c->event_center_.register_watcher(EventType::EVENT_SKILL_USED,s,c->roundCount,0,false,
        [f](BattleContext* b,const BattleEvent& e){
            if(e.actor!=f)return;
            auto& marks=b->getPet(f).marks;
            int which=e.used_attribute?confuse:setback;
            if(!has_mark(marks,which))return;
            remove_mark(marks,which);
            auto st=b->is_second_mover(f)?State::BATTLE_SECOND_ACTION_END:State::BATTLE_FIRST_ACTION_END;
            auto& elem=b->ws.view_elementalAttributes[f];
            Effect fx(2098,0,f,0,EffectArgs(std::vector<int>{f,b->on_stage[f],e.used_attribute,elem[0],elem[1]}),after);
            auto ce=std::make_unique<ContinuousEffect>(fx,st,f,1,b->roundCount);
            ce->once_=true;
            b->register_soulmark_effect(st,f,std::move(ce));
            if(e.used_attribute)b->ws.skill_pp_cost_multiplier[f]*=2;
            else{
                b->ws.restraint_view[f]=1;
                b->ws.force_involve[f]=false;
                elem[0]=elem[1]=0;
            }
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2098,BattleCallbackCopy::Audited);
    c->event_center_.register_watcher(EventType::EVENT_OPPONENT_DEFEATED,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            auto& self=b->getPet(s);
            if(e.actor!=s||!has_mark(self.marks,triumph))return;
            remove_mark(self.marks,triumph);
            g_core->heal_amount(b,s,resolve_pet_max_hp(self));
            for(int i=0;i<5;i++)g_core->pp_restore_slot(b,s,b->on_stage[s],i);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2098,BattleCallbackCopy::Audited);
    return EffectResult::kOk;
}
EffectResult start(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner;
    auto& p=c->getPet(s);
    if(any_int_or(p.on_stage_storage[clean],-1)==c->roundCount){
        int n=g_core->dispel_active_anomalies(c,s);
        n+=g_core->clear_stat_drops(c,s);
        if(n>0)p.on_stage_storage[fast]=c->roundCount;
    }
    if(2*p.hp>resolve_pet_max_hp(p))p.on_stage_storage[clean]=c->roundCount+1;
    return EffectResult::kOk;
}
EffectResult order(BattleContext* c,const SoulNodeArgs& a){
    if(any_int_or(c->getPet(a.owner).on_stage_storage[fast],-1)==c->roundCount)
        ++c->ws.preemptive_level[a.owner];
    return EffectResult::kOk;
}
EffectResult finishPhase(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner,f=1-s;
    auto& p=c->getPet(s);
    auto& q=c->getPet(f);
    auto& pending=p.on_stage_storage[victim];
    if(any_int_or(pending,-1)==c->on_stage[f]&&!has_mark(q.marks,setback)&&!has_mark(q.marks,confuse)){
        add_mark(p.marks,triumph,"凯旋预言",1);
        pending=-1;
    }
    if(p.hp>0&&p.hp*2<resolve_pet_max_hp(p)){
        ElfPet* best=nullptr;
        for(auto& ally:c->seerRobot[s].elfPets)
            if(&ally!=&p&&ally.hp>0&&(!best||ally.hp>best->hp))best=&ally;
        if(best){
            int old=p.hp;
            p.hp=std::min(best->hp,resolve_pet_max_hp(p));
            best->hp=std::min(old,resolve_pet_max_hp(*best));
        }
        g_core->pp_restore(c,s,1,false);
    }
    return EffectResult::kOk;
}
}
SOUL_PROGRAM(2098,{
    SOUL_NODE(State::OPERATION_ENTER_EXIT_STAGE,&entry,false,false,SoulScope::STAGE,true),
    SOUL_NODE(State::BATTLE_ROUND_START,&start,false,false,SoulScope::STAGE,true),
    SOUL_NODE(State::BATTLE_FIRST_MOVE_RIGHT,&order,false,false,SoulScope::STAGE,true),
    SOUL_NODE(State::BATTLE_ROUND_END,&finishPhase,false,false,SoulScope::STAGE,true)
});
SOUL_MARK_HOOKS(2098,nullptr,&erasePredictions);
