// 2372–2375 是技能的唱词来源，持有后的共享触发由 2456 处理（effect_des 309）。
#include "common.h"
#include "../add09_songs.h"
#include "../meiheweite_bao_runtime.h"
namespace {
using namespace songs09;
constexpr auto ok=EffectResult::kOk;
EffectResult verse(BattleContext* c,const EffectArgs& a,int kind){
    auto& r=runtime09(c,a.int_args[0]);
    r.round=c->roundCount;r.verse=kind;
    return ok;
}
EffectResult praise(BattleContext* c,const EffectArgs& a){return verse(c,a,0);}
EffectResult hymn(BattleContext* c,const EffectArgs& a){return verse(c,a,1);}
EffectResult story(BattleContext* c,const EffectArgs& a){return verse(c,a,2);}
EffectResult lullaby(BattleContext* c,const EffectArgs& a){return verse(c,a,3);}
EffectResult song(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],n=0;
    int available[4];
    for(int i=0;i<4;i++)if(!value(c,kind+10*s+i))available[n++]=i;
    if(n) add(c,s,available[choose_skill_range(*c,2378,0,s,1-s,0,n-1)]);
    return ok;
}
EffectResult sunrise(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],t=1-s;
    if(meiheweite_bao::has_bao(c,t,c->on_stage[t])){
        ++c->ws.preemptive_level[s];
        c->ws.must_hit_grant[s]=true;
    }
    return ok;
}
EffectResult burn09(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],t=1-s,burn=2;
    if(meiheweite_bao::has_bao(c,t,c->on_stage[t]) && g_core->has_active_anomaly(c,t,burn)){
        // 转化不是附加：剩余回合照搬，不看免疫和抗性（Fight Lab《梅赫维特》M3-4）。
        const int left=g_core->get_abnormal_status_end_round(c,t,burn)-c->roundCount;
        if(g_core->cure_anomalies(c,t,&burn,1))g_core->apply_anomaly_raw(c,t,22,left,s);
    }
    return ok;
}
EffectResult bypass09(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],step=a.int_args[2],pct=a.int_args[3];
    c->ws.ignore_shield[s]=true;
    auto& r=runtime09(c,s);
    if(r.wired)return ok;
    r.wired=true;
    c->event_center_.register_watcher(EventType::EVENT_HIT,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.actor!=s || b->ws.skill_type_view[s]==int(SkillType::Attribute))return;
            auto& st=runtime09(b,s);
            b->ws.damage_add_pct[s]+=st.bonus;
            st.bonus=0;
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2383);
    c->register_damage_effect(DamagePhase::FINAL_CORRECT,s,DamageEffectCategory::AMP,
        [s,step,pct](BattleContext* b,int){
            auto& d=b->resolvedDamage;
            if(d.attackerId!=s || !b->ws.ignore_shield[s] || d.final<=0 || step<=0)return;
            int ignored=std::min(d.final,b->getPet(1-s).shield_bank_.total());
            runtime09(b,s).bonus=ignored/step*pct;
        });
    return ok;
}
EffectResult legacy09(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],slot=c->on_stage[s],pct=a.int_args[2];
    auto& store=c->getPet(s).on_stage_storage;
    if(store.count(2379))return ok;
    store[2379]=true;
    c->event_center_.register_watcher(EventType::EVENT_DEATH,s,c->roundCount,0,false,
        [s,slot,pct](BattleContext* b,const BattleEvent& e){
            if(e.target!=s || e.slot!=slot)return;
            auto& me=b->seerRobot[s].elfPets[slot];
            if(!me.on_stage_storage.erase(2379))return;
            me.soulmark_storage[23791]=true;
            b->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,s,b->roundCount,0,false,
                [s,slot,pct](BattleContext* w,const BattleEvent& enter){
                    if(enter.actor!=s)return;
                    auto& m=w->seerRobot[s].elfPets[slot].soulmark_storage;
                    // 接棒者下场，恢复它的抗性本体，保留它后来取得的其他变更。
                    if(auto it=m.find(23792);it!=m.end()){
                        auto& old=w->seerRobot[s].elfPets[std::any_cast<int>(it->second)].damage_resist;
                        old.crit_pct-=pct; old.fixed_pct-=pct; old.percent_pct-=pct;
                        m.erase(it);
                    }
                    if(!m.erase(23791))return;
                    m[23792]=w->on_stage[s];
                    auto& res=w->getPet(s).damage_resist;
                    res.crit_pct+=pct; res.fixed_pct+=pct; res.percent_pct+=pct;
                    w->sync_damage_resist_view(s);
                },WatcherScope::TEAM);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2379);
    return ok;
}
}
SKILL_EFFECT(2372,praise)
SKILL_EFFECT(2373,hymn)
SKILL_EFFECT(2374,story)
SKILL_EFFECT(2375,lullaby)
SKILL_EFFECT(2378,song)
SKILL_EFFECT(2379,legacy09)
SKILL_EFFECT(2382,sunrise)
SKILL_EFFECT(2383,bypass09)
SKILL_EFFECT(2384,burn09)
