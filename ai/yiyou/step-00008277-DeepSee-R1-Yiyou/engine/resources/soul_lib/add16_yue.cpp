#include "common.h"
#include "../add16_yue.h"
namespace {
using namespace yue16;
constexpr int first=2107001, used=2107002, reducing=2107003;
// 卫岳篇 S2：减疗只在存活在场期间有效，死亡与回合末不得重复撤销。
void stop_reducing(BattleContext* c,int s) {
    if(c->getPet(s).on_stage_storage.erase(reducing)) c->heal_mod_pct[1-s]+=50;
}
EffectResult enter(BattleContext* c,const EffectArgs& a) {
    int s=a.int_args[0];
    auto& st=c->getPet(s).on_stage_storage;
    st[first]=c->roundCount;
    // 反击中会同步判定卫岳阵亡，随后立刻尝试恢复，早于排队投递的死亡事件。
    // 此处只撤掉在场效果，不拦截死亡。双盾解放仍归正式死亡事件。
    g_core->register_death_interceptor(c,DeathInterceptor{21070+s,s,true,
        [s](BattleContext* b,int side,int slot,int,DefeatCause){
            if(side==s && slot==b->on_stage[s]) stop_reducing(b,s);
            return false;
        }});
    c->event_center_.register_watcher(EventType::EVENT_SKILL_USED,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            auto& v=b->getPet(s).on_stage_storage;
            if(e.actor==1-s && any_int_or(v[first])==b->roundCount) {
                v[used]=true;
                open(b,s,e.used_attribute?hood:shield);
            }
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2107);
    c->event_center_.register_watcher(EventType::EVENT_DEATH,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.target!=s||e.slot!=b->on_stage[s]) return;
            stop_reducing(b,s);
            bool red=has(b,s,shield),pink=has(b,s,hood);
            int end=b->roundCount+2;
            if(red) b->register_damage_effect(DamagePhase::AMP,s,DamageEffectCategory::AMP,
                [end](BattleContext* x,int o){
                    auto& d=x->resolvedDamage;
                    if(x->roundCount<=end && d.attackerId==o && d.isRed) { d.addPct+=100; d.final*=2; }
                },EffectScope::TEAM);
            if(pink) b->register_pink_damage_effect(PinkDamagePhase::AMP,s,
                [end](BattleContext* x,int o){
                    auto& d=x->resolvedPink;
                    if(x->roundCount<=end && d.actor==o && d.target!=o) d.final=d.final*150/100;
                },EffectScope::TEAM);
            if(red&&pink) b->grant_immunity(1-s,ImmunityType::HEAL_BLOCK,coverage_all(),0,3,0,true,
                                            EffectScope::TEAM,0,2107);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2107);
    return EffectResult::kOk;
}
EffectResult start(BattleContext* c,const EffectArgs& a) {
    int s=a.int_args[0];
    auto& st=c->getPet(s).on_stage_storage;
    if(has(c,s,shield)) c->ws.damage_add_pct[s]+=50;
    if(c->roundCount==any_int_or(st[first])+1&&!st.contains(used))
        for(int k:{shield,hood}) open(c,s,k);
    if(st.try_emplace(reducing,true).second) c->heal_mod_pct[1-s]-=50;
    return EffectResult::kOk;
}
EffectResult end(BattleContext* c,const EffectArgs& a) {
    stop_reducing(c,a.int_args[0]);
    return EffectResult::kOk;
}
EffectResult priority(BattleContext* c,const EffectArgs& a) {
    int s=a.int_args[0],i=c->roundChoice[s][1];
    if(c->roundChoice[s][0]==1&&i>=0&&i<5){
        for(const auto& row:c->getPet(s).skills[i].rawEffectRecords)
            if((row.effect_id==1976&&has(c,s,shield))||(row.effect_id==1977&&has(c,s,hood)))
                ++c->ws.preemptive_level[s];
    }
    return EffectResult::kOk;
}
}
SOUL_PROGRAM(2107,{SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,enter,false,false,SoulScope::STAGE,true),
    SoulMarkNodeRef(State::BATTLE_ROUND_START,start),
    SoulMarkNodeRef(State::BATTLE_FIRST_MOVE_RIGHT,priority),
    SoulMarkNodeRef(State::BATTLE_OLD_ROUND_END_2,end)})
