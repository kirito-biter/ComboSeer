// effect_info 2122–2124, DES 253. Resolve the hood break only once per outstanding source.
#include "common.h"
#include "add09_carrier.h"
#include "../add11_shared.h"
namespace {
using namespace add11;
EffectResult hood(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],pp=a.int_args[3];
    auto& p=c->getPet(s);
    p.hood_bank_.add(0,a.int_args[2],2122,0);
    local(p,2122)=pp;
    if(!local(p,2122001)){
        local(p,2122001)=1;
        c->event_center_.register_watcher(EventType::EVENT_SHIELD_BROKEN,s,c->roundCount,0,false,
            [s](BattleContext* b,const BattleEvent& e){
                if(e.target!=s)return;
                auto& pet=b->getPet(s);
                int& amount=local(pet,2122);
                if(amount>0&&!pet.hood_bank_.quantity_of(2122)){
                    g_core->pp_restore(b,s,amount,false);
                    amount=0;
                }
            },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2122);
    }
    return EffectResult::kOk;
}
EffectResult spring(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],t=1-s;
    // 推定：同句式，依据 1959／1297／1978 三场真服，本编号无直接样本
    if(g_core->break_round_effects(c,t)!=BreakResult::SUCCESS)return EffectResult::kOk;
    bool applied=anomaly_triggered(g_core->apply_anomaly(c,t,27,random_anomaly_duration(),s));
    constexpr int ids[]={1,8,4};
    for(int i=0;i<layer(c->getPet(s),core);++i)
        applied|=anomaly_triggered(g_core->apply_anomaly(c,t,ids[i],random_anomaly_duration(),s));
    if(!applied)g_core->drain_hp(c,s,t,a.int_args[2]);
    return EffectResult::kOk;
}
EffectResult doubleHit(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],t=1-s;
    bool boosted=false;
    for(int i=0;i<6;++i)boosted|=c->ability_levels[s][i]>0||c->ability_levels[t][i]<0;
    int pct=a.int_args[2]*(boosted?2:1);
    if(pct>=100||roll_skill_gate(*c,2124,0,s,t,pct,100))amp_extra(c,s,100);
    return EffectResult::kOk;
}
SKILL_EFFECT(2122,hood);
SKILL_EFFECT(2123,spring);
SKILL_EFFECT(2124,doubleHit);
}
