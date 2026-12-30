// effect_icon 2097，effect_des 524、525。决斗转第五后，由第五槽负担 PP。
#include "common.h"
#include "../add19_state.h"
#include "../add17_hope.h"
namespace {
using namespace add19;
constexpr int pendingDuel=2516001;
void beginDuel(BattleContext* c,int s){
    if(!duel(c->getPet(s))&&!duel(c->getPet(1-s))){
        for(int i:{0,1}){
            set(c->getPet(i),"骑士决斗",1);
            g_core->dispel_active_anomalies(c,i);
            // 战斗入口约定骑士决斗只换执行技，保留点选槽的先制，扣实际第五槽的 PP（参考 4911:144）。
            c->getPet(i).on_stage_storage[2516]=true;
        }
    }
}
EffectResult finishEntry(BattleContext* c,const SoulNodeArgs& a){
    if(c->getPet(a.owner).on_stage_storage.erase(pendingDuel))
        beginDuel(c,a.owner);
    return EffectResult::kOk;
}
EffectResult enter(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner;
    // S1-1、时点一览 47–52：中切在收包时激活，登场判定需等双方操作完毕。
    // 双方一起换时不能给马上要离场的旧对手挂决斗。首发和阵亡补位维持原时点。
    if(c->currentState==State::OPERATION_CHOOSE_SKILL_MEDICAMENT)
        c->getPet(s).on_stage_storage[pendingDuel]=true;
    else
        beginDuel(c,s);
    if(c->plugin_storage.contains(992516000))return EffectResult::kOk;
    c->plugin_storage[992516000]=true;
    c->event_center_.register_watcher(EventType::EVENT_SKILL_USED,s,c->roundCount,0,false,
        [](BattleContext* b,const BattleEvent& e){
            if(e.actor<0||e.actor>1)return;
            const int side=e.actor;
            auto& pet=b->getPet(side);
            if(!pet.on_stage_storage.erase(2516))return;
            // engine.mjs CONVERT_SELECTED_MOVE 同时切换 move、slot。
            // 出手时才交给第五槽，选招先制不变，扣费仍走正常的行动结束时点。
            const auto& src=b->ws.skill_effect_source[side];
            if(src.active && src.source_owner==side && src.slot==4 && e.skill_id==pet.skills[4].id)
                b->roundChoice[side][1]=4;
        },WatcherScope::TEAM,c->watcher_valid_id[s],2516);
    for(auto type:{EventType::EVENT_SWAP,EventType::EVENT_DEATH})
        c->event_center_.register_watcher(type,s,c->roundCount,0,false,
            [](BattleContext* b,const BattleEvent& e){
                int i=e.type==EventType::EVENT_SWAP?e.actor:e.target;
                int slot=e.type==EventType::EVENT_SWAP?b->prev_on_stage_slot[i]:b->on_stage[i];
                if(slot<0||slot>=6)return;
                auto& p=b->seerRobot[i].elfPets[slot];
                if(!count(p,"骑士决斗"))return;
                set(p,"骑士决斗",0);
                // 524→525 是一次转化，危机感按队累计，换回不再加。
                set(p,"骑士决斗·落败",p.id==4911?4:1);
                for(auto& ally:b->seerRobot[i].elfPets)
                    if(ally.soulMark.id==2386)
                        ally.soulmark_storage[hope17::danger]=hope17::dangerOf(ally)+1;
                set(b->getPet(1-i),"骑士决斗",0);
            },WatcherScope::TEAM,c->watcher_valid_id[s],2516);
    c->event_center_.register_watcher(EventType::EVENT_HP_EXHAUSTED,s,c->roundCount,0,false,
        [](BattleContext* b,const BattleEvent& e){
            int i=e.target;
            if(!onstage_has_soul_mark(b,i,2516)||living(b,i)>0)return;
            auto& speed=b->getPet(i).numericalBase[NumericalPropertyIndex::SPEED];
            if(speed>0){
                speed=std::max(0,speed-170);
                //
                if(speed>0)g_core->revive_pet(b,i,b->on_stage[i],1);
            }
        },WatcherScope::TEAM,c->watcher_valid_id[s],2516);
    return EffectResult::kOk;
}
EffectResult start(BattleContext* c,const SoulNodeArgs& a){
    const int s=a.owner;
    for(int i:{0,1}){
        auto& p=c->getPet(i);
        if(count(p,"骑士决斗")&&p.on_stage_storage.contains(2516)&&c->roundChoice[i][0]==1)
            c->ws.skill_effect_source[i]={true,i,4,c->on_stage[i]};
        if(living(c,i)==1)set(p,"骑士决斗·落败",0);
        if((count(p,"骑士决斗")||(count(p,"骑士决斗·落败")&&c->getPet(1-i).id==4911))
           &&(p.skills[4].pp==0||p.skills[4].is_locked||p.skills[4].id<=0))c->suppress_extra_action(i);
    }
    if(c->getPet(s).hp>c->getPet(1-s).hp){
        for(int i=0;i<6;i++)g_core->stat_change(c,s,i,1);
        g_core->pp_restore(c,s,4,false);
    }else if(c->getPet(s).hp<c->getPet(1-s).hp){
        c->ws.boost_pierced[1-s]=true;
        c->plugin_storage[992516010+s]=c->roundCount;
    }
    return EffectResult::kOk;
}
EffectResult priority(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner;
    auto* round=std::any_cast<int>(&c->plugin_storage[992516010+s]);
    if(round&&*round==c->roundCount)++c->ws.preemptive_level[s];
    return EffectResult::kOk;
}
EffectResult tick(BattleContext* c,const SoulNodeArgs& a){
    auto& p=c->getPet(a.owner);
    set(p,"骑士决斗·落败",count(p,"骑士决斗·落败")-1);
    return EffectResult::kOk;
}
SOUL_PROGRAM(2516,{SOUL_NODE(State::OPERATION_ENTER_EXIT_STAGE,&enter,false,false,SoulScope::STAGE,true),
                   SOUL_NODE(State::OPERATION_ENTER_STAGE,&finishEntry,false,false,SoulScope::STAGE,true),
                   SOUL_NODE(State::BATTLE_ROUND_START,&start,false,false,SoulScope::STAGE,true),
                   SOUL_NODE(State::BATTLE_FIRST_MOVE_RIGHT,&priority,false,false,SoulScope::STAGE,true),
                   // 当轮的击败、被击败时点也在四轮内。
                   SOUL_NODE(State::BATTLE_ROUND_COMPLETION,&tick,false,false,SoulScope::STAGE,true)})
}
