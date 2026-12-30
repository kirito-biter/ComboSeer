// effect_icon 1781。https://wiki.biligame.com/seer/精灵:4187
#include "common.h"
namespace {
EffectResult origin(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner,t=a.opp;
    if(a.host_slot!=c->on_stage[s]||c->getPet(s).soulMark.id!=1781)return EffectResult::kOk;
    const auto& db=c->getPet(s).soulMark.args.owned_int_args;
    if(db.size()!=4)throw std::runtime_error("effect_icon 1781 needs four parameters");
    for(int id=0;id<kOfficialAbnormalStatusSlotCount;++id){
        if(!g_core->has_active_anomaly(c,s,id))continue;
        bool boosted=false;
        for(int i=0;i<6;++i)boosted|=c->ability_levels[t][i]>0;
        if(boosted)g_core->transfer_stat_boosts_as(c,t,s,s);
        else g_core->attach_random_anomalies(c,t,anomaly_pool_all(),db.at(0),100,s,ChanceSource::SoulMark);
        return EffectResult::kOk;
    }
    c->ws.damage_reduce_add[s][0]+=db.at(1);
    c->event_center_.register_watcher(EventType::EVENT_TAKE_DAMAGE,s,c->roundCount,1,false,
        [s,t,threshold=db.at(2)](BattleContext* b,const BattleEvent& e){
            if(e.target==s&&e.actor==t&&e.damage_kind==static_cast<int>(DamageKind::NORMAL)&&e.amount>threshold)
                g_core->apply_anomaly(b,t,20,random_anomaly_duration(),s);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],1781);
    return EffectResult::kOk;
}
}
SOUL_PROGRAM(1781,{SOUL_NODE(State::BATTLE_ROUND_START,&origin,false,false,SoulScope::STAGE,true)})
