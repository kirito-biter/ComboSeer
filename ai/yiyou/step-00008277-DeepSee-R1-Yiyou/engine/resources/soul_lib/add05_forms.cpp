// effect_icon 2148。印记归受击精灵，形态归持有者，下一击随登场重新武装。
// https://wiki.biligame.com/seer/圣谕邪魇
#include "pets_a_stage.h"
#include "../add05_rules.h"
namespace {
using namespace add05;
using Node=const SoulNodeArgs&;
EffectResult enter(C c,Node a){
    int s=a.owner;
    change(c,s,value(c,s,form));
    // 选择期穿透只处理封招；570 的次数免攻在红伤 BLOCK 段另行查询。
    // 攻方先于守方执行，只跨过本次普通免攻检查，在 DETECT 前恢复原标记。
    c->register_damage_effect(DamagePhase::BLOCK,s,DamageEffectCategory::AMP,[](C b,int side){
        auto& d=b->resolvedDamage;
        if(d.attackerId!=side||!d.isRed||d.skip_routine_block||!value(b,side,ready,true))return;
        d.skip_routine_block=true;
        value(b,side,214809,true)=1;
    });
    c->register_damage_effect(DamagePhase::DETECT,s,DamageEffectCategory::AMP,[](C b,int side){
        if(b->resolvedDamage.attackerId==side&&value(b,side,214809,true)){
            b->resolvedDamage.skip_routine_block=false;
            value(b,side,214809,true)=0;
        }
    });
    c->register_pink_damage_effect(PinkDamagePhase::IMMUNE,s,[](C b,int side){
        auto& p=b->resolvedPink;
        if(p.target==side&&(p.tier==PinkDamageTier::PERCENT)==bool(value(b,side,form)))p.final=0;
    });
    c->event_center_.register_watcher(EventType::EVENT_REMOVAL_IMMUNED,s,c->roundCount,0,false,
        [s](C b,const BattleEvent& e){
            if(e.target==s&&!selected(b,1-s))layer(b,s,!value(b,s,form));
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2148);
    c->event_center_.register_watcher(EventType::EVENT_HIT,s,c->roundCount,0,false,
        [s](C b,const BattleEvent& e){
            if(e.actor==s&&attack(b,s))layer(b,s,value(b,s,form));
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2148);
    // 词条 234、235：印记留在被标记者身上，换人后攻击它的队友也能触发。
    // 每方只装一次，防止邪魇重新上场造成重复响应。
    if(c->getPet(s).soulmark_storage.try_emplace(214810,true).second)
        c->event_center_.register_watcher(EventType::EVENT_ATTACK_RESOLVED,s,c->roundCount,0,false,
            [s](C b,const BattleEvent& e){
                // 圣谕邪魇 S3-1：命中后即使被挡至零也判圣诰。邪诲只吸实际红伤。
                if(e.actor!=s||e.target!=1-s)return;
                const int red=b->ws.round_taken_attack_damage[1-s];
                auto& h=value(b,1-s,holy);auto& d=value(b,1-s,dark);
                if(!h&&!d)return;
                for(int i=0;i<h;++i)
                    g_core->apply_anomaly_checked(b,1-s,7,random_anomaly_duration(),s,70,ChanceSource::SoulMark);
                if(red<=0)return;
                for(int i=0;i<d;++i)absorb(b,s,red*70/100,DamageKind::PERCENT_VALUE);
                auto* move=selected(b,s);
                if(move&&red>move->power){if(h)--h;if(d)--d;}
            },WatcherScope::TEAM);
    return ok;
}
EffectResult protect(C c,Node a){
    int s=a.owner;
    if(!selected(c,1-s)){
        immune(c,s,ImmunityType::BREAK,214807);
        immune(c,s,ImmunityType::STAT_CLEAR,214808);
    }
    return ok;
}
EffectResult order(C c,Node a){
    int s=a.owner;
    if(attack(c,s)&&value(c,s,ready,true)){
        ++c->ws.preemptive_level[s];
        c->ws.must_hit_grant[s]=true;
        c->grant_penetration(s,1,true,false,0,1,RuleCategory::PENETRATE_ATTACK,EffectScope::ON_STAGE,2148);
    }
    return ok;
}
EffectResult end(C c,Node a){
    int s=a.owner;
    if(used(c,s)&&attack(c,s))value(c,s,ready,true)=0;
    value(c,1-s,previous)=c->ws.round_taken_attack_damage[s];
    value(c,1-s,stamp)=c->roundCount+1;
    return ok;
}
#define AT05(when,fn) SOUL_NODE(State::when,&pets_a::on_stage<fn>,false,false,SoulScope::STAGE,true)
SOUL_PROGRAM(2148,{AT05(OPERATION_ENTER_EXIT_STAGE,enter),AT05(OPERATION_PROTECTION_MECHANISM_1,protect),AT05(BATTLE_FIRST_MOVE_RIGHT,order),AT05(BATTLE_ROUND_REDUCTION_NEW_ROUND_END,end)})
}
