// effect_icon 1340/2206。首登判断保存在精灵身上，转化走红伤 BLOCK。
#include "add12_common.h"
namespace {
using namespace add12;
void protect(BattleContext* c,int s,int id,int start,int rounds,bool reflect){
    c->rule_center_.grant_immune(s,static_cast<int>(ImmunityType::ANOMALY),coverage_all(),0,
        rounds,start,id,false,EffectScope::ON_STAGE,c->on_stage[s],0,id);
    if(reflect)c->rule_center_.grant_reflect(s,c->on_stage[s],id,s,rounds,EffectScope::ON_STAGE,0,start);
}
EffectResult enter_mountain(BattleContext* c,const SoulNodeArgs& a){
    if(a.host_slot!=c->on_stage[a.owner] || (!onstage_has_soul_mark(c,a.owner,2206) && !onstage_has_soul_mark(c,a.owner,1340)))return EffectResult::kOk;
    int s=a.owner;
    auto& p=c->getPet(s);
    int id=p.soulMark.id;
    bool adv=id==2206;
    if(p.soulmark_storage.contains(id)){
        if(adv)p.shield_bank_.add(ShieldBank::kSoulShieldPriority,row(c,s).at(0),id,0);
        return EffectResult::kOk;
    }
    p.soulmark_storage[id]=true;
    protect(c,s,id,c->roundCount,1,adv);
    c->register_damage_effect(DamagePhase::BLOCK,s,DamageEffectCategory::BLOCK,
        [adv,id,first=c->roundCount](BattleContext* b,int side){
            auto& d=b->resolvedDamage;
            auto& host=b->getPet(side);
            // 时点一览266：穿盔不穿伤转体。四泪仍由管线的挡伤抑制统一处理。
            if(!d.isRed||d.defenderId!=side||d.skip_routine_block||d.final<=0)return;
            if(adv){
                if(host.on_stage_storage.contains(id))return;
                host.on_stage_storage[id]=true;
                if(first==b->roundCount)host.soulmark_storage.erase(id);
            }else if(first!=b->roundCount)return;
            int amount=d.final;
            d.final=0;
            g_core->heal_amount(b,side,amount);
        });
    return EffectResult::kOk;
}
EffectResult hills(BattleContext* c,const SoulNodeArgs& a){
    if(a.host_slot!=c->on_stage[a.owner] || (!onstage_has_soul_mark(c,a.owner,2206) && !onstage_has_soul_mark(c,a.owner,1340)))return EffectResult::kOk;
    int s=a.owner,n=0,m=0;
    for(int i=0;i<6;++i){
        auto& ally=c->seerRobot[s].elfPets[i];
        auto& foe=c->seerRobot[1-s].elfPets[i];
        n+=i!=c->on_stage[s]&&ally.id>0&&ally.hp>0;
        m+=i!=c->on_stage[1-s]&&foe.id>0&&foe.hp<=0;
    }
    int off=c->getPet(s).soulMark.id==2206;
    c->ws.damage_add_pct[s]+=n*row(c,s).at(off);
    c->ws.dodge_rate[s]+=m*row(c,s).at(off+1)/100.f;
    return EffectResult::kOk;
}
EffectResult mercy(BattleContext* c,const SoulNodeArgs& a){
    if(a.host_slot!=c->on_stage[a.owner] || (!onstage_has_soul_mark(c,a.owner,2206) && !onstage_has_soul_mark(c,a.owner,1340)))return EffectResult::kOk;
    int s=a.owner;
    auto& p=c->getPet(s);
    int id=p.soulMark.id;
    bool adv=id==2206;
    int bank=adv&&p.soulmark_storage.contains(id)?p.shield_bank_.total()+p.cover:0;
    int other=c->getPet(1-s).hp;
    if(p.hp+bank>other)protect(c,s,id,c->roundCount+1,adv?2:1,true);
    if(p.hp+bank<other){
        int before=p.hp;
        g_core->heal_amount(c,s,(resolve_pet_max_hp(p)+bank)/row(c,s).at(adv?3:2));
        if(p.hp>before)g_core->deal_pink_damage(c,1-s,p.hp-before,DamageKind::PERCENT_VALUE,s);
    }
    return EffectResult::kOk;
}
}
#define MOUNTAIN_NODES SOUL_NODE(State::OPERATION_ENTER_EXIT_STAGE,&enter_mountain,false,false,SoulScope::STAGE,false),ADD12_NODE(BATTLE_ROUND_START,hills),ADD12_NODE(BATTLE_ROUND_END,mercy)
SOUL_PROGRAM(1340,{MOUNTAIN_NODES})
SOUL_PROGRAM(2206,{MOUNTAIN_NODES})
