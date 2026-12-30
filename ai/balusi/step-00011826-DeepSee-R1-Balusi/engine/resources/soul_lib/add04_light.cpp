// effect_icon.effect_id 922 / effect_des 597. See docs/add-04.md.
#include "common.h"
#include "../add04_display.h"
#include "../add04_light.h"
#include "../damage_amp.h"
namespace {
using namespace light04;
EffectResult enter(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);
    auto& p=c->getPet(s);
    if(p.on_stage_storage.count(92204))return EffectResult::kOk;
    p.on_stage_storage[92204]=true;
    auto watch=[&](EventType e,auto fn){
        c->event_center_.register_watcher(e,s,c->roundCount,0,false,fn,WatcherScope::ON_STAGE,c->watcher_valid_id[s]);
    };
    // 灵神篇 S1：新一招未造成有效红伤（属性、打盔等）时记录归零。
    watch(EventType::EVENT_SKILL_USED,[s](BattleContext* b,const BattleEvent& e){
        if(e.actor==1-s)b->getPet(s).soulmark_storage[received]=0;
    });
    watch(EventType::EVENT_TAKE_DAMAGE,[s](BattleContext* b,const BattleEvent& e){
        if(e.target==s && e.damage_kind==int(DamageKind::NORMAL))
            b->getPet(s).soulmark_storage[received]=e.amount;
    });
    // S2-1、S3：先手受致死时在死亡成立前重生，否则会跳过本轮反打。
    DeathInterceptor rebirth;
    rebirth.owner=s;
    rebirth.source_effect_id=922;
    rebirth.sees_hp_consume=true;
    // 同源拦截器会被重登覆盖，镜像两边都按本次死亡方找灵神。
    rebirth.fn=[](BattleContext* b,int s,int slot,int,DefeatCause){
        if(slot!=b->on_stage[s] || !onstage_has_soul_mark(b,s,922))return false;
        auto& p=b->getPet(s);auto& mem=p.soulmark_storage;
        if(read(p,revived) || g_core->revive_pet(b,s,slot,resolve_pet_max_hp(p))<=0)return false;
        mem[revived]=1;
        // 灵神 S2-1、术语一「重生」：复活是重置，同时补满有限 PP。
        for(int i=0;i<5;++i)g_core->pp_restore_slot(b,s,slot,i);
        int n=g_core->clear_stat_boosts(b,1-s);
        bool broken=g_core->break_round_effects(b,1-s)==BreakResult::SUCCESS;
        // 本场战斗免下一次，普通次数票由异常结算扣除。换人时保留，但只保护原精灵。
        if(n||broken)b->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),0,0,
            92204,false,EffectScope::TEAM,1,922,ImmunityTier::Modern,
            [s,slot](const BattleContext* ctx,int){return ctx->on_stage[s]==slot;});
        mem[boostUntil]=b->roundCount+1; // S3 的两轮含重生当轮
        if(read(p,layers)){
            g_core->dispel_active_anomalies(b,s);
            mem[divine]=1;
            b->ignore_pp[s]=true;
            // S4-2 即刻转系，已选中的后手技也不扣 PP。
            b->ws.skill_pp_cost_consumed[s]=true;
            b->ws.view_elementalAttributes[s][0]=223;
            b->ws.view_elementalAttributes[s][1]=0;
            if(selected(b,s,2468)||selected(b,s,2603)){
                b->ws.skill_element_grant_valid[s]=true;
                b->ws.skill_element_grant[s][0]=223;
                b->ws.skill_element_grant[s][1]=0;
            }
            for(int t:{s,1-s})b->rule_center_.grant_switch_lock(s,597,t,1,b->roundCount+1,EffectScope::ON_STAGE,b->round_effect_valid_id[t]);
        }
        return true;
    };
    g_core->register_death_interceptor(c,rebirth);
    c->register_pink_damage_effect(PinkDamagePhase::PINK_TO_TRUE_IMMUNE,s,[](BattleContext* b,int side){
        auto& r=b->resolvedPink;
        if(r.actor==side && read(b->getPet(side),divine)){r.true_damage=r.raw;r.final=0;}
    },EffectScope::ON_STAGE);
    return EffectResult::kOk;
}
EffectResult start(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);auto& p=c->getPet(s);
    if(read(p,divine)){
        int n=read(p,layers)/2;
        p.soulmark_storage[layers]=n;
        p.soulmark_storage[divine]=int(n>0);
        c->ignore_pp[s]=n>0;
        if(!n){
            // 灵神篇 36–43：最后一层耗尽即退系。选择期的双向锁切在此结束，
            // 不能让对手带着已失效的锁切被断出强化（14569）。
            std::vector<int> expired;
            for(const auto& t:c->rule_center_.entries())
                if(t.category==RuleCategory::SWITCH_LOCK && t.source_owner==s && t.source_effect_id==597)
                    expired.push_back(t.source_id);
            for(int handle:expired)c->rule_center_.revoke(handle);
        }else{
            c->ws.skill_pp_cost_consumed[s]=true; // S4-2 神灵期间不消耗 PP
            c->ws.view_elementalAttributes[s][0]=223;c->ws.view_elementalAttributes[s][1]=0;
            for(int t:{s,1-s})c->rule_center_.grant_switch_lock(s,597,t,1,c->roundCount+1,EffectScope::ON_STAGE,c->round_effect_valid_id[t]);
        }
    }
    return EffectResult::kOk;
}
EffectResult power(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);auto& p=c->getPet(s);
    // 圣光灵神（觉）S3。普通技和继承第五共用复活乘区，不再各自翻威力。
    if(read(p,revived)&&read(p,boostUntil)>=c->roundCount
       && c->ws.skill_type_view[s]!=int(SkillType::Attribute))
        amp_extra(c,s,100);
    return EffectResult::kOk;
}
EffectResult after(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);
    if(c->skill_use_seq[s]>c->ws.skill_use_seq_round_start[s] && c->ws.skill_type_view[s]!=int(SkillType::Attribute)){
        int n=read(c->getPet(s),received)/2;
        if(n>0)g_core->deal_pink_damage(c,1-s,n,DamageKind::FIXED,s);
    }
    return EffectResult::kOk;
}
}
SOUL_PROGRAM(922,{
 SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,&enter,false,false,SoulScope::STAGE),
 SoulMarkNodeRef(State::BATTLE_ROUND_START,&start,false,false,SoulScope::STAGE),
 SoulMarkNodeRef(State::BATTLE_FIRST_SKILL_EFFECT,&power,false,false,SoulScope::STAGE),
 SoulMarkNodeRef(State::BATTLE_SECOND_SKILL_EFFECT,&power,false,false,SoulScope::STAGE),
 SoulMarkNodeRef(State::BATTLE_FIRST_AFTER_ACTION,&after,false,false,SoulScope::STAGE),
 SoulMarkNodeRef(State::BATTLE_SECOND_AFTER_ACTION,&after,false,false,SoulScope::STAGE)})
ADD04_DISPLAY_INT(3311040,"神途之熠")
ADD04_DISPLAY_INT(3311045,"诀别已解锁")
ADD04_DISPLAY_INT(3311041,"神灵系")
ADD04_DISPLAY_INT(3311042,"首次复活已用")
ADD04_DISPLAY_INT(3311043,"复活威力翻倍至")
ADD04_DISPLAY_INT(3311044,"上次受到攻击伤害")
