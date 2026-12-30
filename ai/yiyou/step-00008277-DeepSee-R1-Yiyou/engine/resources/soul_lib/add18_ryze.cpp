// effect_icon 2471，effect_des 455–458。加速逐次存到期轮，交错只认加速实际扣血。
#include "common.h"
namespace {
constexpr int hit=4865180,last=4865182,prev=4865183;
int pink18(BattleContext* b,int s,int n,DamageKind k){
    int before=b->getPet(1-s).hp;
    g_core->deal_pink_damage(b,1-s,n,k,s);
    return before-b->getPet(1-s).hp;
}
EffectResult timeEnter(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);
    auto& m=c->getPet(s).soulmark_storage;
    for(int k:{hit,last,prev})m.erase(k);
    c->event_center_.register_watcher(EventType::EVENT_SKILL_USED,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.actor!=s||e.used_attribute)return;
            // 时空加速取速度值，能力等级只参与先后手等动态判定。
            const int speed=b->getPet(s).numericalProperties[NumericalPropertyIndex::SPEED];
            auto& m=b->getPet(s).soulmark_storage;
            if(pink18(b,s,speed*60/100,DamageKind::PERCENT_VALUE)>0)m[hit]=b->roundCount;
            m[prev]=any_int_or(m[last],-10);m[last]=b->roundCount;
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2471);
    c->event_center_.register_watcher(EventType::EVENT_TAKE_DAMAGE,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.target!=s||e.damage_kind!=int(DamageKind::NORMAL))return;
            int sum=0;
            for(int k=0;k<6;++k){
                auto& p=b->seerRobot[1-s].elfPets[k];
                if(p.hp<=0&&!b->is_vanished(1-s,k))sum+=p.numericalBase[NumericalPropertyIndex::HP];
            }
            if(100LL*e.amount>60LL*sum)g_core->vanish_dead_spirits(b,1-s,0,true);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2471);
    return EffectResult::kOk;
}
EffectResult timePriority(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);
    auto& m=c->getPet(s).soulmark_storage;
    for(int k:{last,prev}){
        int age=c->roundCount-any_int_or(m[k],-10);
        if(age>0&&age<=2&&c->roundChoice[s][0]==1)++c->ws.preemptive_level[s];
    }
    return EffectResult::kOk;
}
EffectResult timeJump(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);
    auto& p=c->getPet(s);
    //
    if(p.hp<=0)return EffectResult::kOk;
    int old=p.hp;
    g_core->heal_amount(c,s,(resolve_pet_max_hp(p)-old)*60/100);
    int amount=p.hp-old;
    if(amount>0)pink18(c,s,amount,DamageKind::PERCENT_VALUE);
    if(amount<=200){
        g_core->apply_anomaly(c,1-s,39,random_anomaly_duration(),s);
        g_core->dispel_active_anomalies(c,s);
    }
    return EffectResult::kOk;
}
EffectResult timeCross(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a),t=1-s;
    //
    if(c->getPet(s).hp<=0||c->getPet(t).hp<=0||
       any_int_or(c->getPet(s).soulmark_storage[hit],-1)==c->roundCount)return EffectResult::kOk;
    constexpr int fixed=1000; // effect_des 458
    const int lost=pink18(c,s,fixed,DamageKind::FIXED);
    //
    // 截断的固伤判档。未扣血时不能沿用上一段的 resolvedPink。
    const auto& dmg=c->resolvedPink;
    const int amount=lost>0 && dmg.target==t && dmg.actor==s && dmg.true_damage==0
                     ? dmg.final : 0;
    g_core->heal_amount(c,s,lost);
    if(amount>400){
        //
        g_core->drain_hp_amount(c,t,s,fixed);
    }else if(amount<200){
        c->rule_center_.grant_switch_lock(s,2471,t,2,c->roundCount+1,EffectScope::ON_STAGE,c->round_effect_valid_id[t]);
    }else{
        int r=c->roundCount+1;
        c->register_damage_effect(DamagePhase::REDUCE_PCT,s,DamageEffectCategory::MITIGATE,
            [r](BattleContext* b,int u){
                auto& d=b->resolvedDamage;
                if(r==b->roundCount&&d.defenderId==u&&d.isRed)d.reduce_general(60);
            },EffectScope::TEAM);
    }
    return EffectResult::kOk;
}
}
SOUL_PROGRAM(2471,{SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,&timeEnter,false,false,SoulScope::STAGE,true),
 SoulMarkNodeRef(State::BATTLE_FIRST_MOVE_RIGHT,&timePriority,false,false,SoulScope::STAGE,true),
 SoulMarkNodeRef(State::BATTLE_ROUND_END,&timeJump,false,false,SoulScope::STAGE,true),
 SoulMarkNodeRef(State::BATTLE_ROUND_REDUCTION_NEW_ROUND_END,&timeCross,false,false,SoulScope::STAGE,true)})
STATE_DISPLAY(4865182,"时空加速最近触发轮","int")
STATE_DISPLAY(4865183,"时空加速前次触发轮","int")
