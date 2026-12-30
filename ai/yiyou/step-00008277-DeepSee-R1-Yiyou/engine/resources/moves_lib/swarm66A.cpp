// effect_info 1166、2178–2180、2567、2569、1101。参考鲁斯王、阿克希亚篇。
#include "common.h"
#include "../swarm66A.h"
namespace {
using namespace stars66;
EffectResult clearWeak(C c,A a){
    auto p=a.int_args;
    if(g_core->clear_stat_drops(c,p[0])>0)
        register_next_rounds_effect(c,State::BATTLE_FIRST_MOVE_RIGHT,p[0],1166,p[2],
            {p[0],p[1],p[3]},effect_move_right_priority_bonus);
    return ok;
}
template<int mark>
EffectResult resonance(C c,A a){
    int s=a.int_args[0],t=1-s;
    if(active(c->getPet(t),mark))
        c->ws.damage_add_pct[s]+=a.int_args[2]*(c->getPet(s).hp<c->getPet(t).hp?2:1);
    return ok;
}
EffectResult grantIce(C c,A a){
    ice(c,a.int_args[0],a.int_args[2]);return ok;
}
int killers(C c,int s){
    int n=0;
    for(auto& p:c->seerRobot[1-s].elfPets){
        int id=p.commonTrait.effect_id;
        if(p.id>0&&(id==32||id==151))++n;
    }
    return n;
}
EffectResult restoreAccuracy(C c,A a){
    auto v=a.int_args;
    auto& k=c->seerRobot[v[0]].elfPets[v[1]].skills[v[2]];
    if(k.id==v[3])k.accuracy=v[4];
    return ok;
}
EffectResult accuracy(C c,A a){
    int s=a.int_args[0];
    int i=c->roundChoice[s][1];
    if(c->roundChoice[s][0]!=1||i<0||i>=5)return ok;
    auto& k=c->getPet(s).skills[i];
    if(!std::ranges::any_of(k.rawEffectRecords,[](const auto& r){return r.effect_id==2569;}))return ok;
    int n=killers(c,s);
    if(n<=0)return ok;
    // 命中加成只在本轮有效，换下后也要恢复原槽的基础命中。
    auto st=State::BATTLE_OLD_ROUND_END_2;
    Effect e(2569,0,s,0,EffectArgs(std::vector<int>{s,c->on_stage[s],i,k.id,k.accuracy}),restoreAccuracy);
    auto ce=std::make_unique<ContinuousEffect>(e,st,s,1,c->roundCount);
    ce->scope_=EffectScope::TEAM;ce->once_=true;
    c->register_skill_effect(st,s,std::move(ce));
    k.accuracy+=100*n;
    if(n&&roll_skill_percent(*c,2569,0,s,1-s,std::min(100,20*n)))c->ws.skill_pp_cost_multiplier[s]=0;
    return ok;
}
void prepare(C c,int s,int,int id){
    if(!c->plugin_storage.emplace(66025690+s,true).second)return;
    auto st=State::BATTLE_FIRST_MOVE_RIGHT;
    Effect e(id,0,s,-1,EffectArgs(std::vector<int>{s}),accuracy);
    auto ce=std::make_unique<ContinuousEffect>(e,st,s,-1,c->roundCount);
    ce->scope_=EffectScope::TEAM;ce->source_id_=id;
    c->register_skill_effect(st,s,std::move(ce));
}
EffectResult special(C c,A a){
    int s=a.int_args[0];
    if(killers(c,s)&&c->getPet(s).soulMark.id==2546)legacy(c,s);
    return ok;
}
EffectResult absoluteZero(C c,A a){
    auto p=a.int_args;int s=p[0],t=p[1];
    if(roll_skill_percent(*c,1101,0,s,t,p[2]))g_core->force_hp_to_zero(c,t,s);
    return ok;
}
void sacrifice(C c,int s,const std::vector<int>& v){
    int t=1-s;
    int slots[5],n=0;
    for(int i=0;i<5;++i)if(c->getPet(t).skills[i].pp>0)slots[n++]=i;
    for(int i=0;i<v.at(1)&&n;i++){
        int j=choose_skill_range(*c,1101,i+1,s,t,0,n-1);
        g_core->pp_zero_slot(c,t,slots[j],s);slots[j]=slots[--n];
    }
    for(int i=0;i<6;++i)g_core->stat_drop(c,t,i,v.at(2),s);
    c->getPet(s).hp=0;
    g_core->defeat_pet(c,s,c->on_stage[s],t,DefeatCause::HP_CONSUME);
}
void miss(C c,int s,int,int id){
    if(!c->plugin_storage.emplace(66011010+s,true).second)return;
    c->event_center_.register_watcher(EventType::EVENT_SKILL_INVALID,s,c->roundCount,0,false,
        [s](C b,const BattleEvent& e){
            if(e.actor!=s||e.blocked||b->getPet(s).hp<=0)return;
            for(const auto& k:b->getPet(s).skills)if(k.id==e.skill_id)
                for(const auto& r:k.rawEffectRecords)if(r.effect_id==1101){
                    sacrifice(b,s,r.args);return;
                }
        },WatcherScope::TEAM,0,id,BattleCallbackCopy::Audited);
}
CARRY_EFFECT(1101,miss)
SKILL_EFFECT(1166,clearWeak)
EffectResult bonus2178(C c,A a){return resonance<vine>(c,a);}
SKILL_EFFECT(2178,bonus2178)
EffectResult bonus2179(C c,A a){return resonance<flame>(c,a);}
SKILL_EFFECT(2179,bonus2179)
EffectResult bonus2180(C c,A a){return resonance<sea>(c,a);}
SKILL_EFFECT(2180,bonus2180)
SKILL_EFFECT(2567,grantIce)
CARRY_EFFECT(2569,prepare)
SKILL_EFFECT(2569,special)
SKILL_EFFECT(1101,absoluteZero)
}
