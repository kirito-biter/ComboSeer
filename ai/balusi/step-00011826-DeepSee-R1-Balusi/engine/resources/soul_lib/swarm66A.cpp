//
#include "pets_a_stage.h"
#include "../add05_rules.h"
#include "../swarm66A.h"
namespace {
using namespace stars66;
using N=const SoulNodeArgs&;
void brand(C c,int s,int duration){
    int t=1-s,id=c->getPet(s).soulMark.id-2235+vine;
    auto& p=c->getPet(t);
    if(p.hp<=0)return;
    install(c,t);
    add_mark(p.marks,id,id==vine?"星芳之缠":id==sea?"星海之浸":"星火之灼",duration);
    if(!p.on_stage_storage.emplace(660000+id,true).second)return;
    if(id==vine)c->register_damage_effect(DamagePhase::EXTRA_REDUCE,t,DamageEffectCategory::MITIGATE,
        [t](C b,int){
            auto& d=b->resolvedDamage;
            if(d.attackerId==t&&d.isRed&&active(b->getPet(t),vine))d.reduce_extra(50);
        },EffectScope::ON_STAGE,BattleCallbackCopy::Audited);
    if(id==flame)c->grant_immunity(t,ImmunityType::HEAL_BLOCK,coverage_all(),0,0,0,true,
        EffectScope::ON_STAGE,0,flame,ImmunityTier::Modern,
        [t](const BattleContext* b,int){return active(b->seerRobot[t].elfPets[b->on_stage[t]],flame);});
    c->event_center_.register_watcher(EventType::EVENT_TAKE_DAMAGE,t,c->roundCount,0,false,
        [s,t,id](C b,const BattleEvent& e){
            if(e.actor!=s||e.target!=t||e.damage_kind!=int(DamageKind::NORMAL)||e.amount<=0)return;
            auto& defender=b->getPet(t);
            if(!active(defender,id))return;
            int trigger=id==vine?3:id==sea?1:2;
            const auto& el=b->getPet(s).elementalAttributes;
            if(el[0]==trigger||el[1]==trigger){
                remove_mark(defender.marks,id);
                g_core->deal_true_damage(b,t,e.amount,s);
            }else g_core->deal_pink_damage(b,t,e.amount/2,DamageKind::PERCENT_VALUE,s);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[t],id,BattleCallbackCopy::Audited);
}
void apply(C c,int s,int n){
    int t=1-s;
    brand(c,s,n);
    if(c->getPet(s).soulMark.id==2236)
        c->rule_center_.grant_seal(t,-1,sea,t,SealKind::SEAL_ATTRIBUTE,0,n,false,EffectScope::ON_STAGE,
            [t](C b,int,int,bool){return active(b->getPet(t),sea);},0,false,c->roundCount);
}
EffectResult enter(C c,N a){
    int s=a.owner,t=1-s;
    auto& p=c->getPet(s);
    if(g_core->restraint_multiplier(p.elementalAttributes.data(),c->getPet(t).elementalAttributes.data())>1)
        apply(c,s,p.soulMark.args.owned_int_args.at(0));
    if(p.soulMark.id==2236){
        // 引擎巅峰建队统一为满级。伤害耗尽在死亡裁决之前，秒杀与献祭不发此信号。
        c->event_center_.register_watcher(EventType::EVENT_HP_EXHAUSTED,s,c->roundCount,0,false,
            [s,t](C b,const BattleEvent& e){
                auto& host=b->getPet(s);
                if(e.target!=s||host.hp>0||!host.soulmark_storage.emplace(223601,true).second)return;
                g_core->clear_stat_boosts(b,t);
                g_core->break_round_effects(b,t);
                g_core->heal_amount(b,s,resolve_pet_max_hp(host));
                for(int i=0;i<5;++i)g_core->pp_restore_slot(b,s,b->on_stage[s],i);
                if(host.hp>0){
                    host.shield_bank_.add(ShieldBank::kSoulShieldPriority,host.hp,2236,0);
                    host.hood_bank_.add(ShieldBank::kSoulShieldPriority,host.hp,2236,0);
                }
            },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2236,BattleCallbackCopy::Audited);
    }else if(p.soulMark.id==2237){
        auto& v=p.numericalProperties.arr;
        v[0]=v[1]=std::max(v[0],v[1]);
    }
    return ok;
}
EffectResult start(C c,N a){
    int s=a.owner;
    auto& p=c->getPet(s);
    if(p.soulMark.id==2236)c->ws.must_crit[s]=true;
    if(p.soulMark.id==2237){
        auto& v=c->ws.battle_attrs[s].arr;
        v[0]=v[1]=std::max(v[0],v[1]);
    }
    if(p.soulMark.id==2235){
        if(p.hp>c->getPet(1-s).hp)c->ws.damage_reduce_add[s][0]+=p.soulMark.args.owned_int_args.at(2);
        p.on_stage_storage[223501]=int(p.hp<c->getPet(1-s).hp);
    }
    return ok;
}
EffectResult late(C c,N a){
    int s=a.owner;auto& p=c->getPet(s);
    if(p.hp>0&&any_int_or(p.on_stage_storage[223501]))
        g_core->heal_amount(c,s,resolve_pet_max_hp(p)*p.soulMark.args.owned_int_args.at(3)/100);
    return ok;
}
EffectResult after(C c,N a){
    int s=a.owner;
    if(!add05::used(c,s)||!add05::attack(c,s))return ok;
    auto& p=c->getPet(s);
    auto& v=p.soulMark.args.owned_int_args;
    apply(c,s,v.at(1));
    if(p.soulMark.id==2237){
        if(add05::selected(c,s)->type==SkillType::Physical)
            g_core->heal_amount(c,s,resolve_pet_max_hp(p)/v.at(2));
        else g_core->deal_pink_damage(c,1-s,resolve_pet_max_hp(p)/v.at(3),DamageKind::PERCENT_VALUE,s);
    }
    return ok;
}
#define STAR_NODE(st,fn) SOUL_NODE(State::st,&pets_a::on_stage<fn>,false,false,SoulScope::STAGE,false)
#define STAR_COMMON STAR_NODE(OPERATION_ENTER_EXIT_STAGE,enter),STAR_NODE(BATTLE_ROUND_START,start),\
    STAR_NODE(BATTLE_FIRST_ACTION_END,after),STAR_NODE(BATTLE_SECOND_ACTION_END,after)
SOUL_PROGRAM(2235,{STAR_COMMON,STAR_NODE(BATTLE_OLD_ROUND_END_2,late)})
SOUL_PROGRAM(2236,{STAR_COMMON})
SOUL_PROGRAM(2237,{STAR_COMMON})

EffectResult iceEnter(C c,N a){
    int s=a.owner;
    c->register_damage_effect(DamagePhase::REDUCE_PCT,s,DamageEffectCategory::MITIGATE,
        [s](C b,int){auto& d=b->resolvedDamage;if(d.isRed&&d.defenderId==s)d.reduce_general(50);},
        EffectScope::ON_STAGE,BattleCallbackCopy::Audited);
    c->register_pink_damage_effect(PinkDamagePhase::REDUCE_EXTRA,s,[s](C b,int){
        auto& d=b->resolvedPink;
        if(d.target==s&&d.tier==PinkDamageTier::FIXED)d.final/=2;
    });
    c->event_center_.register_watcher(EventType::EVENT_DEATH,s,c->roundCount,0,false,
        [s](C b,const BattleEvent& e){
            if(e.target==s&&e.slot==b->on_stage[s])legacy(b,s);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2546,BattleCallbackCopy::Audited);
    return ok;
}
EffectResult iceRound(C c,N a){
    int s=a.owner;
    bool boosted=add05::up(c,1-s);
    c->getPet(s).on_stage_storage[254602]=int(boosted);
    if(boosted){ice(c,s,3);c->ws.must_crit[s]=true;}
    else if(add05::attack(c,s)){
        c->ws.damage_add_pct[s]+=50;
        for(int i:{0,1,5})c->ws.view_levels[s][i]=std::max(0,c->ws.view_levels[s][i]);
    }
    return ok;
}
EffectResult invert(C c,N a){
    int s=a.owner;
    if(!add05::attack(c,s))return ok;
    if(any_int_or(c->getPet(s).on_stage_storage[254602])){
        for(int i:{2,3})if(c->ws.view_levels[1-s][i]>0)c->ws.view_levels[1-s][i]*=-1;
    }else for(int i:{0,1,5})c->ws.view_levels[s][i]=std::max(0,c->ws.view_levels[s][i]);
    return ok;
}
#define ICE_NODE(st,fn) SOUL_NODE(State::st,&pets_a::on_stage<fn>,false,false,SoulScope::STAGE,true)
SOUL_PROGRAM(2546,{ICE_NODE(OPERATION_ENTER_EXIT_STAGE,iceEnter),ICE_NODE(BATTLE_ROUND_START,iceRound),
    ICE_NODE(BATTLE_FIRST_SKILL_EFFECT,invert),ICE_NODE(BATTLE_SECOND_SKILL_EFFECT,invert)})
}
