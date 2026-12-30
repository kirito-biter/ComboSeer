// 2561，effect_des 582–591。起承转合跟随队伍，谋死跟随目标槽。
#include "common.h"
#include "../add19_state.h"
#include <primitives/battle_primitives.h>
namespace {
using namespace add19;
EffectResult plot(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner,slot=a.host_slot;
    if(slot<0||slot>=6||phase(c,s)>=0)return EffectResult::kOk;
    track_team(c,s);
    c->plugin_storage[992561100+s]=0;
    show_team(c,s);
    // 伤害耗尽与秒杀分别通知。后者的转化、免疫不推进。
    for(auto event:{EventType::EVENT_HP_EXHAUSTED,EventType::EVENT_HP_TO_ZERO})
    c->event_center_.register_watcher(event,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.target!=1-s||e.blocked)return;
            if(e.type==EventType::EVENT_HP_TO_ZERO&&e.slot!=b->on_stage[1-s])return;
            int i=phase(b,s);
            if(i<0||i>=4||!count(b->getPet(1-s),murder[i]))return;
            b->plugin_storage[992561100+s]=i+1;
            show_team(b,s);
            reward(b,s,i,g_core);
            if(i==3){
                // 590 只影响结算，不杀死存活者。先调整立旗快照，再交给正式终局回调。
                auto notify=b->on_finish;
                b->on_finish=[s,notify](BattleContext& end){
                    for(const auto& pet:end.seerRobot[1-s].elfPets)
                        if(pet.hp>0&&latest(pet)>=0)--end.finish_alive_snapshot[1-s];
                    if(notify)notify(end);
                };
            }
        },WatcherScope::TEAM,c->watcher_valid_id[s],2561);
    c->event_center_.register_watcher(EventType::EVENT_TAKE_DAMAGE,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            int t=1-s,j=b->roundChoice[s][1];
            if(e.actor!=s||e.target!=t||b->getPet(t).hp<=0||!onstage_has_soul_mark(b,s,2561)
                ||b->roundChoice[s][0]!=1||j<0||j>=5)return;
            auto& q=b->getPet(t);
            const auto& name=b->getPet(s).skills[j].name;
            if((count(q,murder[0])&&name.starts_with("暗")&&g_core->has_active_anomaly(b,t,6))
               ||(count(q,murder[1])&&name.starts_with("白")&&g_core->has_active_anomaly(b,t,16))
               ||(count(q,murder[2])&&name.starts_with("残")&&g_core->has_active_anomaly(b,t,23))
               ||(count(q,murder[3])&&b->has_any_active_abnormal_status(t)))
                g_core->force_hp_to_zero(b,t,s);
        },WatcherScope::TEAM,c->watcher_valid_id[s],2561);
    return EffectResult::kOk;
}
EffectResult opening(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner,t=1-s;
    c->ws.damage_reduce_add[s][0]+=10*std::max(0,phase(c,s));
    if(latest(c->getPet(t))<0)c->plugin_storage[992561000+s]=c->roundCount;
    else{
        // 56 = 圣灵·暗影，双系或单系中，分别选攻击和受击最有利的一项。
        auto& grant=c->ws.skill_element_grant[s];
        grant[0]=56;grant[1]=0;
        auto* target=c->ws.view_elementalAttributes[t];
        for(int id:{16,13}){
            int option[]={id,0};
            if(g_core->restraint_multiplier(option,target)>g_core->restraint_multiplier(grant,target))grant[0]=id;
        }
        c->ws.skill_element_grant_valid[s]=true;
        int j=c->roundChoice[t][1];
        if(c->roundChoice[t][0]==1&&j>=0&&j<5){
            auto& el=c->ws.view_elementalAttributes[s];
            auto& move=c->getPet(t).skills[j];
            for(int id:{16,13}){
                int option[]={id,0};
                if(g_core->restraint_multiplier(move.element,option)<g_core->restraint_multiplier(move.element,el)){
                    el[0]=id;el[1]=0;
                }
            }
        }
    }
    return EffectResult::kOk;
}
EffectResult finale(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner,t=1-s;
    auto* round=std::any_cast<int>(&c->plugin_storage[992561000+s]);
    if(round&&*round==c->roundCount&&g_core->break_round_effects(c,t)==BreakResult::SUCCESS){
        for(int id=0;id<=kOfficialAbnormalStatusMaxId;id++){
            if(!g_core->has_active_anomaly(c,s,id))continue;
            int n=g_core->get_abnormal_status_end_round(c,s,id)-c->roundCount;
            // 仅反馈，保留自身异常。
            g_core->apply_anomaly_checked(c,t,id,std::max(n,1),s,100,ChanceSource::SoulMark);
        }
    }
    return EffectResult::kOk;
}
SOUL_PROGRAM(2561,{SOUL_NODE(State::OPERATION_ENTER_EXIT_STAGE,&plot,false,true,SoulScope::ROSTER,true),
                   SOUL_NODE(State::BATTLE_ROUND_START,&opening,false,false,SoulScope::STAGE,true),
                   SOUL_NODE(State::BATTLE_ROUND_END,&finale,false,false,SoulScope::STAGE,true)})
}
