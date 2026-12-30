#pragma once
// 词条 268–270、566、567。跨插件只共享持有者的公开印记与原语。
#include <primitives/battle_primitives.h>
namespace stars66 {
using C=BattleContext*;
using A=const EffectArgs&;
constexpr auto ok=EffectResult::kOk;
constexpr int vine=268,sea=269,flame=270,curse=567;
inline bool active(const ElfPet& p,int id){
    return std::ranges::any_of(p.marks,[id](const Mark& m){return m.id==id&&m.count>0;});
}
inline bool frostArmor(C c,int s){
    if(c->block_offstage_to_onstage)return false;
    for(int i=0;i<6;++i){
        auto& p=c->seerRobot[s].elfPets[i];
        if(i!=c->on_stage[s]&&p.hp>0&&!p.is_locked&&p.soulMark.id==2546)return true;
    }
    return false;
}
// 附着在受术者身上。只在该方首次取得印记时安装倒计时和离场清理。
inline EffectResult tick(C c,A a){
    auto& marks=c->getPet(a.int_args[0]).marks;
    for(int id:{vine,sea,flame,curse})tick_mark_count(marks,id);
    return ok;
}
inline void install(C c,int s){
    if(!c->plugin_storage.emplace(66002680+s,true).second)return;
    auto st=State::BATTLE_ROUND_REDUCTION_NEW_ROUND_END;
    Effect e(vine,0,s,-1,EffectArgs(std::vector<int>{s}),tick);
    auto ce=std::make_unique<ContinuousEffect>(e,st,s,-1,c->roundCount);
    ce->scope_=EffectScope::TEAM;
    c->register_soulmark_effect(st,s,std::move(ce));
    c->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,s,c->roundCount,0,false,
        [s](C b,const BattleEvent& ev){
            int old=b->prev_on_stage_slot[s];
            if(ev.actor!=s||old<0||old>=6)return;
            for(int id:{vine,sea,flame,curse})remove_mark(b->seerRobot[s].elfPets[old].marks,id);
        },WatcherScope::TEAM,0,vine,BattleCallbackCopy::Audited);
}
inline EffectResult iceStart(C c,A a){
    int s=a.int_args[0];
    if(active(c->getPet(s),curse))c->ws.must_crit[s]=true;
    return ok;
}
inline void ice(C c,int s,int rounds){
    install(c,s);
    add_mark(c->getPet(s).marks,curse,"冰呪",rounds);
    if(!c->plugin_storage.emplace(66005670+s,true).second)return;
    auto st=State::BATTLE_FIRST_MOVE_RIGHT;
    Effect e(curse,0,s,-1,EffectArgs(std::vector<int>{s}),iceStart);
    auto ce=std::make_unique<ContinuousEffect>(e,st,s,-1,c->roundCount);
    ce->scope_=EffectScope::TEAM;
    c->register_soulmark_effect(st,s,std::move(ce));
    c->register_default_damage_effect(DamagePhase::REDUCE_FLAT,s,DamageEffectCategory::AMP,
        [s](C b,int){
            if(b->resolvedDamage.attackerId==s&&active(b->getPet(s),curse))
                b->getPet(s).on_stage_storage[56701]=b->resolvedDamage.final;
        },BattleCallbackCopy::Audited);
    c->register_default_damage_effect(DamagePhase::REDUCE_END,s,DamageEffectCategory::AMP,
        [s](C b,int){
            auto& d=b->resolvedDamage;
            if(d.attackerId!=s||!active(b->getPet(s),curse))return;
            int base=any_int_or(b->getPet(s).on_stage_storage[56701]);
            d.final+=std::max(0,base-d.final)/5;
        },BattleCallbackCopy::Audited);
}
inline void legacy(C c,int s){
    int t=1-s;
    if(c->has_round_effects(t)){
        g_core->break_round_effects(c,t);
        g_core->apply_anomaly_checked(c,t,15,random_anomaly_duration(),s,100,ChanceSource::SoulMark);
    }else{
        if(!c->plugin_storage.emplace(66002546+s,true).second)return;
        const int slot=c->on_stage[s];
        c->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,s,c->roundCount,0,false,
            [s,slot](C b,const BattleEvent& e){
                if(e.actor!=s||b->prev_on_stage_slot[s]!=slot||!b->plugin_storage.erase(66002546+s))return;
                ice(b,s,3);
            },WatcherScope::TEAM,0,2546,BattleCallbackCopy::Audited);

    }
}
}
