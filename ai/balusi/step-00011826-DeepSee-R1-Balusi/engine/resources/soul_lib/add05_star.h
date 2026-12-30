#pragma once
// 903 的站场部分。原有之佑和之赐仍按 ROSTER 运行。
// https://wiki.biligame.com/seer/瀚宇星皇
#include "pets_a_stage.h"
#include "../add05_star.h"
#include "../damage_amp.h"
namespace star05 {
using Node=const SoulNodeArgs&;
inline EffectResult protect(C c,Node a){
    int s=a.owner;
    immune(c,s,ImmunityType::STAT_DROP,90321);
    if(!c->is_boss_challenge){
        immune(c,s,ImmunityType::PINK_DAMAGE,90322);
        c->add_resist_boost(s,a.host_slot,BattleContext::ResistLayer::SoulMark,0,100,100);
    }
    if(!stage(c,s,90323)){
        stage(c,s,90323)=1;
        c->register_damage_effect(DamagePhase::REDUCE_PCT,s,DamageEffectCategory::MITIGATE,
            [](C b,int side){
                auto& d=b->resolvedDamage;
                int& charges=stage(b,side,reduce);
                if(d.defenderId==side&&d.isRed&&d.final>0&&charges>0){
                    d.reduce_extra(50);--charges;
                }
            });
    }
    return ok;
}
inline EffectResult prepare(C c,Node a){
    int s=a.owner;
    auto p=selected(c,s);
    if(!p)return ok;
    // 原招命中会消费次数型增伤，先保存本次获得的加成。
    stage(c,s,attackBonus)=0;
    for(const auto& grant:c->attack_boost_grants[s])stage(c,s,attackBonus)+=grant.pct;
    if(p->id==30381)c->ws.crit_rate_add[s]+=std::min(100,20*(1+value(c,s,critUses)));
    if(stage(c,s,priority)>c->roundCount)c->ws.preemptive_level[s]+=2;
    // 1096 命宇轮回，星皇篇 M4-3：翻倍独立于套装的通用增伤，怒二段也继承。
    if(stage(c,s,amp)>c->roundCount && attack(c,s))amp_extra(c,s,100);
    if(attack(c,s)&&stage(c,s,boost)){
        c->ws.preemptive_level[s]+=2;
        --stage(c,s,boost);
    }
    return ok;
}
inline EffectResult invalid(C c,Node a){
    int s=a.owner;
    auto p=selected(c,s);
    if(!p||!used(c,s))return ok;
    if(p->id==30381)++value(c,s,critUses);
    if(c->ws.skill_exec_result[s]==SkillExecResult::SKILL_INVALID)arm(c,s,p->id);
    return ok;
}
inline EffectResult extra(C c,Node a){
    if(stage(c,a.owner,pending))wrath(c,a.owner);
    return ok;
}
}
