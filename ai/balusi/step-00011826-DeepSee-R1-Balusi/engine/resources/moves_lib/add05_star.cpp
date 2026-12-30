// 1094–1097。1095 对手用招的监测绑自身，1097 触发后的封攻和封属绑对手。
// https://wiki.biligame.com/seer/瀚宇星皇
#include "foe_bound.h"
#include "common.h"
#include "use_window.h"
#include "../add05_star.h"
namespace {
using namespace star05;
EffectResult wrath_action(C c,Arg a){wrath(c,a.int_args[0]);return ok;}
EffectResult roll(C c,Arg a){
    int s=a.int_args[0];
    arm(c,s,a.int_args[1]);
    return ok;
}
void after(C c,int s,int move,int id){
    for(State st:{State::BATTLE_FIRST_AFTER_ACTION_END,State::BATTLE_SECOND_AFTER_ACTION_END,
                  State::BATTLE_FIRST_EXTRA_ACTION,State::BATTLE_SECOND_EXTRA_ACTION}){
        bool extra=st==State::BATTLE_FIRST_EXTRA_ACTION||st==State::BATTLE_SECOND_EXTRA_ACTION;
        Effect e(id,0,s,0,EffectArgs({s,move}),extra?wrath_action:roll);
        c->register_skill_effect(st,s,std::make_unique<ContinuousEffect>(e,st,s,1,c->roundCount));
    }
}
EffectResult cleanse(C c,Arg a){
    int s=a.int_args[0];
    if(g_core->break_round_effects(c,1-s)==BreakResult::SUCCESS)random_two(c,s,1094);
    if(g_core->clear_stat_boosts_as(c,1-s,s)>0){
        stage(c,s,bonus)=c->roundCount+1;stage(c,s,chanceEnd)=c->roundCount+3;
        stage(c,s,epoch)=c->round_effect_valid_id[s];
    }
    after(c,s,30376,1094);return ok;
}
EffectResult retaliate(C c,Arg a){
    int s=a.int_args[0],t=1-s;
    if(c->roundCount<a.int_args[1]||c->roundCount>=a.int_args[1]+3||c->round_effect_valid_id[s]!=a.int_args[2]||
       c->watcher_valid_id[s]!=a.int_args[3])return ok;
    if(!selected(c,t))return ok;
    if(a.int_args[4]){
        if(used(c,t)&&attack(c,t))g_core->deal_pink_damage(c,t,maximum(c,t)/3,DamageKind::PERCENT_VALUE,s);
    }else if(!attack(c,t))g_core->pp_reduce(c,t,choose_skill_range(*c,1095,0,s,t,1,3));
    return ok;
}
// 窗口只记在施放者身上，每轮给实际对手安排当轮两类响应。
// 对手更换或清自己的窗口不应移除星皇的门。
EffectResult watch_turn(C c,Arg a){
    int s=a.int_args[0],t=1-s,start=a.int_args[1];
    if(c->roundCount<start)return ok;
    for(auto st:{State::BATTLE_FIRST_BEFORE_SKILL_HIT,State::BATTLE_SECOND_BEFORE_SKILL_HIT,
                 State::BATTLE_FIRST_AFTER_ACTION,State::BATTLE_SECOND_AFTER_ACTION}){
        int post=st==State::BATTLE_FIRST_AFTER_ACTION||st==State::BATTLE_SECOND_AFTER_ACTION;
        Effect e(1095,0,t,0,EffectArgs({s,start,c->round_effect_valid_id[s],c->watcher_valid_id[s],post}),retaliate);
        auto node=std::make_unique<ContinuousEffect>(e,st,t,1,c->roundCount);
        node->source_id_=1095;
        c->register_skill_effect(st,t,std::move(node));
    }
    return ok;
}
EffectResult portal(C c,Arg a){
    int s=a.int_args[0];
    int start=c->round_effect_start_round(s,3);
    c->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),0,0,0,false,EffectScope::TEAM,2,1095);
    register_round_effect(c,State::BATTLE_ROUND_START,s,1095,3,{s,start},watch_turn);
    watch_turn(c,EffectArgs({s,start}));
    after(c,s,25294,1095);return ok;
}
EffectResult take(C c,Arg a){
    int s=a.int_args[0];
    if(used(c,s)){
        int n=maximum(c,1-s)/3;
        if(c->getPet(s).hp*2<maximum(c,s))n*=2;
        absorb(c,s,n,DamageKind::PERCENT_VALUE);
    }
    return ok;
}
EffectResult cycle(C c,Arg a){
    int s=a.int_args[0],delta=c->getPet(s).hp*2<maximum(c,s)?2:1;
    for(int i=0;i<6;i++)g_core->stat_change(c,s,i,delta);
    for(auto st:{State::BATTLE_FIRST_AFTER_ACTION,State::BATTLE_SECOND_AFTER_ACTION})
        register_cast_window<take>(c,st,s,1096,4,{s});
    after(c,s,25295,1096);return ok;
}
EffectResult stun(C c,Arg a){
    int s=a.int_args[0];
    // 亘古圣辰决 M2-1：增减伤及锁伤后的攻击终伤。
    if(c->resolvedDamage.attackerId==s && c->resolvedDamage.final<280)g_core->apply_anomaly(c,1-s,7,random_anomaly_duration(),s);
    if(c->getPet(1-s).hp>0)foe_bound::seal(c,s,1097,SealKind::SEAL_ATTACK,1,false,c->roundCount+1);
    return ok;
}
EffectResult ancient(C c,Arg a){
    int s=a.int_args[0];
    for(auto st:{State::BATTLE_FIRST_AFTER_ACTION,State::BATTLE_SECOND_AFTER_ACTION})
        register_round_effect(c,st,s,1097,1,{s},stun);
    after(c,s,30380,1097);return ok;
}
}
SKILL_EFFECT(1094,cleanse)
SKILL_EFFECT(1095,portal)
SKILL_EFFECT(1096,cycle)
SKILL_EFFECT(1097,ancient)
