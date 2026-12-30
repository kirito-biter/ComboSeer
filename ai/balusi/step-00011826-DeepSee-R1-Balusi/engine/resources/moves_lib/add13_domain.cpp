// 1666/1667/2229/2539/2540，effect_des 126/127。https://wiki.biligame.com/seer/精灵:4184
#include "common.h"
namespace {
constexpr auto ok=EffectResult::kOk;
// 同 k_dual_domain.cpp 的领域来源与绝对截止轮。读取原账，不能用登场轮推测，2229 能重开。
bool active(BattleContext* c,int s){
    int mark=c->getPet(s).soulMark.id;
    if(mark!=1935&&mark!=1780)return false;
    int k=(mark==1935?990193500:990178000)+10*s;
    auto& bag=c->plugin_storage;
    return bag.count(k)&&any_int_or(bag.at(k))&&c->roundCount<any_int_or(bag.at(k+1));
}
EffectResult combo(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    if(active(c,s)){
        int lo=a.int_args[2],hi=a.int_args[4];
        c->ws.combo_count_resolver[s]=[s,lo,hi](BattleContext* b){
            return choose_skill_range(*b,1666,0,s,1-s,lo,hi);
        };
    }
    return ok;
}
EffectResult vortex(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],t=1-s;
    g_core->apply_anomaly(c,t,28,2,s);
    c->rule_center_.grant_switch_lock(s,1667,t,2,c->roundCount+1,
        EffectScope::ON_STAGE,c->round_effect_valid_id[s]);
    return ok;
}
void raiseAll(BattleContext* c,int s){
    for(int i=0;i<6;++i)g_core->stat_change(c,s,i,1);
}
EffectResult arpeggio(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],n=a.int_args[2];
    auto& bag=c->getPet(s).on_stage_storage;
    int start=c->round_effect_start_round(s,n);
    bag[222901]=start+n;
    bag[222902]=c->round_effect_valid_id[s];
    if(start==c->roundCount)raiseAll(c,s);
    if(bag.count(222903))return ok;
    bag[222903]=1;
    for(auto event:{EventType::EVENT_SKILL_USED,EventType::EVENT_BREAK,EventType::EVENT_STAT_BOOSTS_LOST})
        c->event_center_.register_watcher(event,s,c->roundCount,0,false,
            [s](BattleContext* b,const BattleEvent& e){
                auto& bag=b->getPet(s).on_stage_storage;
                if(any_int_or(bag[222901])<=b->roundCount)return;
                if(e.type==EventType::EVENT_SKILL_USED){
                    if(e.actor==s&&any_int_or(bag[222902])==b->round_effect_valid_id[s])raiseAll(b,s);
                }else if(e.target==s){
                    g_core->retrigger_entrance(b,s,b->on_stage[s]);
                    if(e.type==EventType::EVENT_BREAK)bag[222901]=0;
                }
            },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2229);
    return ok;
}
EffectResult lower(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],n=0;
    for(int i:{0,1})if(c->ws.preemptive_level[i]==a.int_args[2])++n;
    if(n)register_next_rounds_effect(c,State::BATTLE_FIRST_MOVE_RIGHT,s,2540,a.int_args[3],
        {1-s,s,-n*a.int_args[4]},effect_move_right_priority_bonus);
    return ok;
}
bool carried(const ElfPet& p){
    for(auto& k:p.skills)for(auto& rec:k.rawEffectRecords)if(rec.effect_id==2539)return true;
    return false;
}
void enable(BattleContext* c,int s){
    auto& p=c->getPet(s);
    if(!carried(p))return;
    for(auto& k:p.skills)
        k.register_usability_effect(2539,SkillUsabilityEffectType::IgnorePP,active(c,s));
}
EffectResult update(BattleContext* c,const EffectArgs& a){
    enable(c,a.int_args[0]);return ok;
}
// 在出招时记录对方五槽，结算后只撤回本次技能恢复；药品、主动切换另走操作阶段。
EffectResult finish(BattleContext* c,const EffectArgs& a){
    int t=a.int_args[0],s=1-t;
    auto& bag=c->getPet(t).on_stage_storage;
    if(!bag.count(253900)||!active(c,s)||!carried(c->getPet(s)))return ok;
    for(int i=0;i<5;++i){
        auto& k=c->getPet(t).skills[i];
        int cap=any_int_or(bag.at(253900+i));
        if(c->roundChoice[t][1]==i)cap=std::max(0,cap-c->ws.skill_pp_cost_multiplier[t]);
        if(k.pp>cap)k.pp=cap;
    }
    bag.erase(253900);
    return ok;
}
void carry(BattleContext* c,int s,int,int){
    auto& bag=c->seerRobot[s].elfPets[0].soulmark_storage;
    if(bag.count(253901))return;
    bag[253901]=1;
    enable(c,s);
    c->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){if(e.actor==s)enable(b,s);},WatcherScope::TEAM);
    c->event_center_.register_watcher(EventType::EVENT_SKILL_USED,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.actor!=1-s||!active(b,s)||!carried(b->getPet(s)))return;
            auto& p=b->getPet(1-s);
            for(int i=0;i<5;++i)p.on_stage_storage[253900+i]=p.skills[i].pp;
        },WatcherScope::TEAM);
    for(State st:{State::OPERATION_ENTER_EXIT_STAGE,State::BATTLE_ROUND_COMPLETION,State::BATTLE_FIRST_AFTER_ACTION_END,State::BATTLE_SECOND_AFTER_ACTION_END}){
        bool ending=st==State::BATTLE_ROUND_COMPLETION||st==State::OPERATION_ENTER_EXIT_STAGE;
        int owner=ending?s:1-s;
        Effect e(2539,0,owner,-1,EffectArgs(std::vector<int>{owner}),ending?update:finish);
        auto ce=std::make_unique<ContinuousEffect>(e,st,owner,-1,c->roundCount);
        ce->source_id_=2539;
        ce->scope_=EffectScope::TEAM;
        c->register_skill_effect(st,owner,std::move(ce));
    }
}
}
SKILL_EFFECT(1666,combo)
SKILL_EFFECT(1667,vortex)
SKILL_EFFECT(2229,arpeggio)
// 招式在断回合/消强事件中可能刚重新开域。命中时立即同步技能可用性。
SKILL_EFFECT(2539,update)
CARRY_EFFECT(2539,carry)
SKILL_EFFECT(2540,lower)
