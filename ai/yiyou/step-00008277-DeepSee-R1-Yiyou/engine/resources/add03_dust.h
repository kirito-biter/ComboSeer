#pragma once
// effect_des 166、497。魂印和第五授予同一黯穹，刷新持有态，不重复挂钩。
#include <cmath>
namespace add03_dust {
inline double ratio(BattleContext* c,int s,int t){
    return g_core->restraint_multiplier(c->getPet(s).elementalAttributes.data(),
                                        c->getPet(t).elementalAttributes.data());
}
inline EffectResult priority(BattleContext* c,const EffectArgs& a){
    const int s=a.int_args[0],i=c->roundChoice[s][1];
    if(c->roundChoice[s][0]!=1 || i<0 || i>=5 ||
       c->getPet(s).skills[i].type==SkillType::Attribute)return EffectResult::kOk;
    auto& store=c->getPet(s).on_stage_storage;
    if(any_int_or(store[1787])>0)++c->ws.preemptive_level[s];
    if(any_int_or(store[2439])>0)
        c->ws.preemptive_level[s]+=int(std::floor(ratio(c,s,1-s)));
    return EffectResult::kOk;
}
inline void give(BattleContext* c,int s,int id,int count){
    auto& store=c->getPet(s).on_stage_storage;
    store[id]=count;
    if(id==2439 && 2*c->getPet(s).hp<c->getPet(s).numericalBase[NumericalPropertyIndex::HP])
        g_core->break_round_effects(c,1-s);
    // 每段在场只装一组监听。清空次数后无需撤掉下一次授予会用到的钩子。
    if(!store.emplace(2439001,true).second)return;
    const auto st=State::BATTLE_FIRST_MOVE_RIGHT;
    Effect e(2439,0,s,-1,EffectArgs(std::vector<int>{s}),&priority);
    auto ce=std::make_unique<ContinuousEffect>(e,st,s,-1,c->roundCount);
    ce->source_id_=2439;
    c->register_skill_effect(st,s,std::move(ce));
    c->event_center_.register_watcher(EventType::EVENT_SKILL_USED,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& ev){
            if(ev.actor!=s || ev.used_attribute)return;
            auto& x=b->getPet(s).on_stage_storage;
            if(int n=any_int_or(x[1787]);n>0){
                x[1787]=n-1;
                b->ws.damage_add_pct[s]+=80;
                g_core->pp_restore(b,s,2,false);
            }
            if(any_int_or(x[2439]))g_core->pp_restore(b,s,2,false);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2439);
    c->event_center_.register_watcher(EventType::EVENT_HIT,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& ev){
            if(ev.actor!=s || b->ws.skill_type_view[s]==int(SkillType::Attribute))return;
            auto& n=b->getPet(s).on_stage_storage[2439];
            if(!any_int_or(n))return;
            n=0;
            for(int& slot:b->ws.damage_add_extra_mul[s])if(!slot){slot=80;break;}
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2439);
}
}
