// effect_icon 2539、effect_des 517/554。按每段红伤在独立乘区前后的差额记账。
#include "common.h"
#include "../add04_display.h"
#include "../add04_armor.h"
namespace {
using namespace armor04;
constexpr auto ok=EffectResult::kOk;
int get(ElfPet& p,int k){
    auto it=p.soulmark_storage.find(k);
    return it==p.soulmark_storage.end()?0:any_int_or(it->second);
}
bool follower(ElfPet& p,int s,int slot){
    auto it=p.soulmark_storage.find(kFaithTargetStorageKey);
    if(it==p.soulmark_storage.end())return false;
    auto t=std::any_cast<FaithTarget>(&it->second);
    return t&&t->side==s&&t->slot==slot;
}
void adjust(BattleContext* c,int s,bool outgoing){
    auto& d=c->resolvedDamage;
    if((outgoing?d.attackerId:d.defenderId)!=s||d.final<=0)return;
    auto& p=c->getPet(s);if(p.soulMark.id!=2539)return;
    int hp=0,max=0;
    for(auto& q:c->seerRobot[s].elfPets)if(q.id>0&&follower(q,s,c->on_stage[s])){
        hp+=std::max(0,q.hp);max+=resolve_pet_max_hp(q);
    }
    if(!max)return;
    int pct=outgoing?((max-hp)*100/max/10)*15:-(hp*100/max/15)*10;
    int before=d.final;
    d.final=int(1LL*before*(100+pct)/100);
    p.soulmark_storage[delta]=get(p,delta)+std::abs(d.final-before);
}
void alignmentAtStart(BattleContext* c,int side,int slot){
    auto& p=c->seerRobot[side].elfPets[slot];
    int atk=p.numericalProperties[NumericalPropertyIndex::PHYSICAL_ATTACK];
    int sp=p.numericalProperties[NumericalPropertyIndex::SPECIAL_ATTACK];
    p.soulmark_storage.emplace(alignment,(atk>sp)-(atk<sp));
 }
EffectResult enterArmor(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);auto& p=c->getPet(s);
    if(!p.on_stage_storage.emplace(4933045,true).second)return ok;
    int mode=get(p,alignment);
    if(mode)for(auto& q:c->seerRobot[s].elfPets)
        if(q.id>0&&(mode>0||&q==&p))q.soulmark_storage[kFaithTargetStorageKey]=FaithTarget{s,c->on_stage[s]};
    c->register_damage_effect(DamagePhase::AMP_EXTRA,s,DamageEffectCategory::AMP,
        [](BattleContext* b,int owner){adjust(b,owner,true);},EffectScope::ON_STAGE);
    c->register_damage_effect(DamagePhase::REDUCE_TRAIT,s,DamageEffectCategory::MITIGATE,
        [](BattleContext* b,int owner){adjust(b,owner,false);},EffectScope::ON_STAGE);
    return ok;
}
EffectResult endArmor(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);auto& p=c->getPet(s);
    p.soulmark_storage[thought]=get(p,thought)+get(p,delta);
    p.soulmark_storage[delta]=0;
    return ok;
}
EffectResult startArmor(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);auto& p=c->getPet(s);
    int n=get(p,thought),mode=get(p,alignment);if(n<=0||!mode)return ok;
    if(get(p,until)<c->roundCount)p.soulmark_storage[thought]=0;
    if(mode<0)p.soulmark_storage[bonus]=get(p,bonus)+n;
    else {
        std::vector<ElfPet*> recipients;
        for(auto& q:c->seerRobot[s].elfPets)if(q.hp>0&&follower(q,s,c->on_stage[s]))recipients.push_back(&q);
        if(recipients.empty())return ok;
        int share=n/int(recipients.size());
        for(auto q:recipients){
            if(q==&p)g_core->heal_amount(c,s,share);
            else q->hp=std::min(resolve_pet_max_hp(*q),q->hp+share);
        }
    }
    return ok;
}
EffectResult strikeArmor(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);auto& p=c->getPet(s);
    int extra=get(p,bonus);
    if(extra>0&&c->ws.skill_type_view[s]!=int(SkillType::Attribute)){
        p.soulmark_storage[bonus]=0;
        g_core->deal_pink_damage(c,1-s,extra,DamageKind::FIXED,s);
    }
    return ok;
}
}
SOUL_PRE_BATTLE(2539,PreBattlePhase::PANEL_SNAPSHOT,alignmentAtStart);
SOUL_PROGRAM(2539,{
 SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,enterArmor,false,false,SoulScope::STAGE,true),
 SoulMarkNodeRef(State::BATTLE_ROUND_START,startArmor,false,false,SoulScope::STAGE,true),
 SoulMarkNodeRef(State::BATTLE_FIRST_SKILL_EFFECT,strikeArmor,false,false,SoulScope::STAGE,true),
 SoulMarkNodeRef(State::BATTLE_SECOND_SKILL_EFFECT,strikeArmor,false,false,SoulScope::STAGE,true),
 SoulMarkNodeRef(State::BATTLE_ROUND_REDUCTION_NEW_ROUND_END,endArmor,false,false,SoulScope::STAGE,true)})
ADD04_DISPLAY_INT(4933040,"正邪状态")
ADD04_DISPLAY_INT(4933041,"法之意念")
ADD04_DISPLAY_INT(4933042,"邪气待附加固定伤害")
ADD04_DISPLAY_INT(4933043,"意念保护至")
ADD04_DISPLAY_INT(4933044,"本轮意念待结算")
