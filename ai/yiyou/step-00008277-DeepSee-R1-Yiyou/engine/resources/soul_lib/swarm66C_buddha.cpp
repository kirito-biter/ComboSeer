// effect_icon 393、effect_des 434。阵亡时取走提升，下一次真正交接才给接替者。
#include "common.h"
namespace {
EffectResult handoff(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);
    c->event_center_.register_watcher(EventType::EVENT_DEATH,s,c->roundCount,0,false,
        [s](BattleContext* w,const BattleEvent& e){
            if(e.target!=s||e.slot!=w->on_stage[s]||w->getPet(s).soulMark.id!=723)return;
            int t=1-s;
            std::array<int,6> saved{};
            for(int i=0;i<6;i++)saved[i]=std::max(0,w->ability_levels[t][i]);
            if(g_core->clear_stat_boosts_as(w,t,s)>0){
                for(int i=0;i<6;++i)if(w->ability_levels[t][i]>0)saved[i]=0;
                w->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,s,w->roundCount,0,false,
                    [s,saved,epoch=w->watcher_valid_id[s]](BattleContext* b,const BattleEvent& enter){
                        if(enter.actor!=s||b->watcher_valid_id[s]!=epoch+1)return;
                        for(int i=0;i<6;i++)if(saved[i])g_core->stat_change(b,s,i,saved[i]);
                    },WatcherScope::TEAM,0,723);
            }
            for(int i=0;i<5;++i)g_core->pp_zero_slot(w,t,i,s);
            g_core->break_round_effects(w,t);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],723);
    return EffectResult::kOk;
}
}
SOUL_PROGRAM(723,{SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,&handoff,false,false,SoulScope::STAGE,true)})
