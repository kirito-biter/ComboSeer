//
#include "common.h"
#include "../swarm66C_vessel.h"
namespace {
using namespace vessel66;
STATE_DISPLAY(2567600,"神魂之器剩余记录","int")
void backlash(BattleContext* c,int s,int amount){
    int cap=c->getPet(s).numericalBase[NumericalPropertyIndex::HP]/4;
    int hurt=int(std::min<long long>(cap,1LL*amount*(4-remaining(c,s))/4));
    if(hurt>0)g_core->deal_true_damage(c,s,hurt,s);
}
EffectResult deploy(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a),h=c->find_mark_in_roster(s,2567);
    if(h<0)return EffectResult::kOk;
    auto& p=c->seerRobot[s].elfPets[h];
    if(!p.soulmark_storage.emplace(2567601,1).second)return EffectResult::kOk;
    p.soulmark_storage.emplace(key,4);
    // S5、S7：狮盔拦掉技能本身后，复用无效技能的伤害结算，取被挡的量。
    // 仅本印所授、确实拦住且有反噬的那次攻击重算。不能让未命中或穿盔触发。
    constexpr int armor=2567602;
    c->event_center_.register_watcher(EventType::EVENT_SKILL_ARMOR_RESOLVED,s,c->roundCount,0,false,
        [s,h,armor](BattleContext* b,const BattleEvent& e){
            if(e.actor==s&&e.target==1-s&&e.amount==2567&&e.blocked&&b->on_stage[s]==h&&remaining(b,s)<4)
                b->getPet(s).on_stage_storage[armor]=b->skill_use_seq[1-s];
        },WatcherScope::TEAM,0,2567);
    c->invalid_skill_damage_hooks.push_back([s,h,armor](BattleContext* b,int actor){
        if(actor!=1-s||b->on_stage[s]!=h)return false;
        auto& data=b->getPet(s).on_stage_storage;
        auto found=data.find(armor);
        if(found==data.end()||std::any_cast<int>(found->second)!=b->skill_use_seq[actor])return false;
        data.erase(found);
        b->register_damage_effect(DamagePhase::BLOCK,s,DamageEffectCategory::AMP,
            [s,seq=b->skill_use_seq[actor]](BattleContext* w,int){
                auto& hit=w->resolvedDamage;
                if(hit.defenderId!=s||!hit.isRed||hit.final<=0||seq!=w->skill_use_seq[1-s])return;
                BattleEvent ev{EventType::EVENT_DAMAGE_IMMUNED,1-s,s,hit.final,int(w->currentState)};
                ev.damage_kind=int(DamageKind::NORMAL);
                hit.base=hit.afterAdd=hit.afterMul=hit.final=hit.addPct=0;
                hit.mulCoef=0;
                w->event_center_.emit(ev);
            });
        return true;
    });
    // 切入、主动切出、驱逐统一还原这次在场的系别与 PP 权限。
    c->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,s,c->roundCount,0,false,
        [s,h,original=p.elementalAttributes](BattleContext* b,const BattleEvent& e){
            if(e.actor!=s)return;
            auto& pet=b->seerRobot[s].elfPets[h];
            if(b->on_stage[s]!=h){
                pet.elementalAttributes=original;
                for(auto& sk:pet.skills){sk.remove_usability_effect(2567);sk.remove_usability_effect(2605);}
            }
        },WatcherScope::TEAM,0,2567);
    return EffectResult::kOk;
}
EffectResult enter(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);
    auto& p=c->getPet(s);
    if(p.soulMark.id!=2567||!p.on_stage_storage.emplace(key,1).second)return EffectResult::kOk;
    p.soulmark_storage.emplace(key,4);
    c->grant_immunity(s,ImmunityType::LETHAL_DAMAGE,coverage_all(),0,0,25670,true,EffectScope::ON_STAGE,
        1,2567,ImmunityTier::Modern,[s](const BattleContext* b,int){return !divine(b,s);});
    int index=0;
    for(auto type:{ImmunityType::ANOMALY,ImmunityType::STAT_DROP,ImmunityType::PERCENT_DAMAGE,ImmunityType::FIXED_DAMAGE}){
        ++index;
        c->grant_immunity(s,type,coverage_all(),0,0,25670+index,true,EffectScope::ON_STAGE,0,2567,
            ImmunityTier::Modern,[s,index](const BattleContext* b,int){return divine(b,s)&&remaining(b,s)>=index;});
    }
    auto watch=[&](EventType event,auto fn){
        c->event_center_.register_watcher(event,s,c->roundCount,0,false,fn,WatcherScope::ON_STAGE,c->watcher_valid_id[s],2567);
    };
    watch(EventType::EVENT_LETHAL_DAMAGE_IMMUNED,[s](BattleContext* b,const BattleEvent& e){
        if(e.target==s){transform(b,s);backlash(b,s,e.amount);}
        if(e.actor==s&&e.target==1-s)g_core->seal_skill(b,s,1-s,2567,false,true,1,0,true,b->on_stage[s],EffectScope::ON_STAGE,false,100,false);
    });
    watch(EventType::EVENT_DAMAGE_IMMUNED,[s](BattleContext* b,const BattleEvent& e){
        if(e.target==s)backlash(b,s,e.amount);
    });
    watch(EventType::EVENT_LETHAL_DAMAGE_TAKEN,[s](BattleContext* b,const BattleEvent& e){
        if(e.target==s&&!divine(b,s))transform(b,s);
    });
    watch(EventType::EVENT_TAKE_DAMAGE,[s](BattleContext* b,const BattleEvent& e){
        if(e.actor!=s||e.target!=1-s||e.amount<=0||b->getPet(s).hp<=0)return;
        if(b->getPet(1-s).hp>0)
            b->event_center_.emit({EventType::EVENT_LETHAL_DAMAGE_TAKEN,s,1-s,e.amount,e.state});
        else g_core->seal_skill(b,s,1-s,2567,false,true,1,0,true,b->on_stage[s],EffectScope::ON_STAGE,false,100,false);
    });
    return EffectResult::kOk;
}
EffectResult choose(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);
    auto& bar=c->getPet(s).skills;
    for(int i=0;i<4;++i)bar[i].register_usability_effect(2567,SkillUsabilityEffectType::IgnorePP,i<remaining(c,s));
    return EffectResult::kOk;
}
}
SOUL_PROGRAM(2567,{
    SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,&deploy,true,false,SoulScope::ROSTER,true),
    SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,&enter,false,false,SoulScope::STAGE,true),
    SoulMarkNodeRef(State::BATTLE_ROUND_START,&choose,false,false,SoulScope::STAGE,true)})
