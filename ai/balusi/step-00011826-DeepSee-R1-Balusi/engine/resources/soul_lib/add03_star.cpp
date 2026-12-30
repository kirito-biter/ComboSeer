// effect_icon 1245、2030，effect_des 300、418。专属盾只认自己的来源。
#include "pets_a_stage.h"
#include "../moves_lib/add09_carrier.h"
#include <primitives/battle_primitives.h>
namespace {
using Node=const SoulNodeArgs&;
using I=NumericalPropertyIndex;
constexpr auto ok=EffectResult::kOk;
struct Star {
    int visits=0, foeEntered=0, broken=-1, pink=0, red=0, hood=0;
    bool reborn=false, sick=false, petrify=false;
};
Star& state(BattleContext* c,int s){
    auto& p=c->getPet(s);
    auto& a=p.soulmark_storage[p.soulMark.id];
    if(!a.has_value())a=Star{};
    return std::any_cast<Star&>(a);
}
bool sick(BattleContext* c,int s){
    for(int i=0;i<=kOfficialAbnormalStatusMaxId;++i)
        if(g_core->has_active_anomaly(c,s,i))return true;
    return false;
}
bool attach(BattleContext* c,int s,int t,int id,int rounds){
    auto r=g_core->apply_anomaly(c,t,id,rounds,s);
    return anomaly_triggered(r);
}
EffectResult enter(BattleContext* c,Node a){
    int s=a.owner;
    auto& p=c->getPet(s);
    int id=p.soulMark.id;
    auto& x=state(c,s);
    x.petrify=false;
    x.broken=-1;
    // 开场双方同时登场。之后只由对手真实的登场事件置位。
    x.foeEntered=c->currentState==State::OPERATION_ENTER_EXIT_STAGE ? c->roundCount : -1;
    ++x.visits;
    auto& db=p.soulMark.args.owned_int_args;
    if(!x.reborn && (id==2451||x.visits<=db.at(1))){
        int amount=resolve_pet_max_hp(p)/(id==2451?3:db.at(0));
        if(p.shield_bank_.quantity_of(id))p.shield_bank_.refresh_source(id,amount);
        else p.shield_bank_.add(ShieldBank::kSoulShieldPriority,amount,id,0);
    }
    c->register_pink_damage_effect(PinkDamagePhase::REDUCE_EXTRA,s,[id](BattleContext* b,int side){
        auto& d=b->resolvedPink;
        if(d.target==side && (id==2451||d.tier==PinkDamageTier::FIXED))
            d.final=d.final*(100-state(b,side).pink)/100;
    });
    c->register_damage_effect(DamagePhase::REDUCE_PCT,s,DamageEffectCategory::MITIGATE,
        [](BattleContext* b,int side){
            auto& d=b->resolvedDamage;
            if(d.defenderId==side&&d.isRed)d.reduce_general(state(b,side).red);
        });
    if(id!=2451)return ok;
    auto watch=[&](EventType type,auto fn){
        c->event_center_.register_watcher(type,s,c->roundCount,0,false,fn,WatcherScope::ON_STAGE,
                                           c->watcher_valid_id[s],2451);
    };
    watch(EventType::EVENT_ENTER_STAGE,[s](BattleContext* b,const BattleEvent& e){
        if(e.actor==1-s)state(b,s).foeEntered=b->roundCount;
    });
    watch(EventType::EVENT_SHIELD_BROKEN,[s](BattleContext* b,const BattleEvent& e){
        if(e.target==s&&!b->getPet(s).shield_bank_.quantity_of(2451))state(b,s).broken=b->roundCount;
    });
    watch(EventType::EVENT_TAKE_DAMAGE,[s](BattleContext* b,const BattleEvent& e){
        auto& x=state(b,s);
        if(e.damage_kind!=int(DamageKind::TRUE_DMG)||e.amount<=0||x.sick||x.hood<=0||
           (!x.reborn&&e.target!=s)||b->getPet(e.target).hp<=0)return;
        g_core->heal_amount(b,s,x.hood);
        if(g_core->stat_boost_reversal(b,1-s)==StatReversalResult::REVERSED)
            attach(b,s,1-s,37,random_anomaly_duration());
    });
    g_core->register_death_interceptor(c,DeathInterceptor{24510+s,s,false,
        [s](BattleContext* b,int side,int slot,int,DefeatCause cause){
            if(side!=s||b->on_stage[s]!=slot||cause!=DefeatCause::DAMAGE||
               b->is_defeat_effects_suppressed(s)||!onstage_has_soul_mark(b,s,2451)||state(b,s).reborn)return false;
            state(b,s).reborn=true;
            auto& pet=b->getPet(s);
            pet.hood_bank_.refresh_source(2451,0);
            pet.cover=pet.hood_bank_.total();
            state(b,s).hood=0;
            for(int i=0;i<6;i++){
                auto k=I(i);
                pet.numericalBase[k]=std::max(1,(pet.numericalBase[k]+1)/2);
                pet.numericalProperties[k]=pet.numericalBase[k];
                b->ws.battle_attrs[s][k]=pet.numericalBase[k];
            }
            return true;
        }});
    return ok;
}
EffectResult start(BattleContext* c,Node a){
    int s=a.owner,t=1-s;
    auto& p=c->getPet(s);
    auto& x=state(c,s);
    bool up=p.soulMark.id==2451;
    auto& db=p.soulMark.args.owned_int_args;
    int hp=resolve_pet_max_hp(p);
    int def=std::max(1,p.numericalProperties[I::DEFENSE]+p.numericalProperties[I::SPECIAL_DEFENSE]);
    if(up&&!x.reborn&&p.shield_bank_.quantity_of(2451)&&x.foeEntered==c->roundCount)
        if(!attach(c,s,t,38,3))attach(c,s,s,37,3);
    x.sick=sick(c,s)||(x.reborn&&sick(c,t));
    x.red=x.pink=x.hood=0;
    if(x.sick){
        int h=up?hp:std::max(1,p.hp);
        x.red=std::min(100,(up?50:db.at(2))*def/h);
        x.pink=std::min(100,(up?50:db.at(3))*h/def);
        if(x.reborn){x.red=(x.red+1)/2;x.pink=(x.pink+1)/2;}
    }else{
        int lost=0;
        for(auto& sk:c->getPet(t).skills)if(sk.pp>=0)lost+=std::max(0,sk.maxPP-sk.pp);
        x.hood=up?hp/3+lost*resolve_pet_max_hp(c->getPet(t))/100:hp/db.at(4);
        if(x.reborn)x.hood=(x.hood+1)/2;
        if(p.hood_bank_.quantity_of(p.soulMark.id))
            p.hood_bank_.refresh_source(p.soulMark.id,x.hood);
        else p.hood_bank_.add(ShieldBank::kSoulShieldPriority,x.hood,p.soulMark.id,0);
        p.cover=p.hood_bank_.total();
    }
    return ok;
}
EffectResult finish(BattleContext* c,Node a){
    int s=a.owner;
    auto& x=state(c,s);
    auto& p=c->getPet(s);
    p.cover=p.hood_bank_.total();
    if(p.soulMark.id==1583){
        if(x.hood&&!p.hood_bank_.quantity_of(1583))g_core->heal_amount(c,s,resolve_pet_max_hp(p)/p.soulMark.args.owned_int_args.at(5));
    }else{
        if(!x.reborn&&x.broken==c->roundCount)
            for(int i=0;i<5;i++)g_core->pp_restore_slot(c,s,c->on_stage[s],i);
        if(x.sick&&!attach(c,s,1-s,38,random_anomaly_duration()))x.petrify=true;
    }
    return ok;
}
EffectResult after(BattleContext* c,Node a){
    int s=a.owner;
    auto& x=state(c,s);
    if(x.petrify&&c->skill_use_seq[s]>c->ws.skill_use_seq_round_start[s]&&
       c->ws.skill_type_view[s]!=int(SkillType::Attribute)){
        x.petrify=false;
        attach(c,s,1-s,9,random_anomaly_duration());
    }
    return ok;
}
#define STAR_ENTRY SOUL_NODE(State::OPERATION_ENTER_EXIT_STAGE,&pets_a::on_stage<enter>,false,false,SoulScope::STAGE,true)
#define STAR_AT(st,fn) SOUL_NODE(State::BATTLE_##st,&pets_a::on_stage<fn>,false,false,SoulScope::STAGE,true)
SOUL_PROGRAM(1583,{STAR_ENTRY,STAR_AT(ROUND_START,start),STAR_AT(ROUND_REDUCTION_NEW_ROUND_END,finish)})
SOUL_PROGRAM(2451,{STAR_ENTRY,STAR_AT(ROUND_START,start),STAR_AT(ROUND_END,finish),
                    STAR_AT(FIRST_AFTER_ACTION,after),STAR_AT(SECOND_AFTER_ACTION,after)})
#undef STAR_ENTRY
#undef STAR_AT
}
