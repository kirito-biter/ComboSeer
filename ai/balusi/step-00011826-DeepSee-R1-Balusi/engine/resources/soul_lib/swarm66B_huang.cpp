//
// 天机在队友站场时照样消耗，黄月英死亡只停止新增。命中前各检查一次。
#include "common.h"
#include "../swarm66B.h"
#include <primitives/battle_primitives.h>
#include <set>
namespace {
using C=BattleContext;
using R=EffectResult;
using A=const EffectArgs&;
constexpr auto ok=R::kOk;
constexpr int qi=25770100, recorded=25770400, armed=25770500, blocked=25770600, window=25770700;
STATE_DISPLAY(25770100,"我方天机","int")
STATE_DISPLAY(25770101,"对方天机","int")
STATE_DISPLAY(257702,"洞天机","int")
STATE_DISPLAY(257703,"变天机截止回合","int")
STATE_DISPLAY(25770600,"一方攻伤被免疫回合","int")
STATE_DISPLAY(25770601,"二方攻伤被免疫回合","int")

bool alive(C* c,int s){
    int k=c->find_mark_in_roster(s,2577);
    return k>=0 && !c->is_vanished(s,k) && c->seerRobot[s].elfPets[k].hp>0;
}
void collect(C* c,int s){
    if(!alive(c,s))return;
    std::set<int> types;
    for(const auto& sk:c->getPet(1-s).skills)
        if(sk.id>0 && sk.type!=SkillType::Attribute)types.insert(sk.element[0]);
    auto& n=c->plugin_storage[qi+s];
    n=std::min(7,any_int_or(n)+int(types.size()));
    c->plugin_storage[window+s]=c->roundCount;
}
void share(C* c,int s){
    if(!onstage_has_soul_mark(c,s,2577))return;
    auto mask=std::any_cast<uint64_t>(&c->plugin_storage[recorded+s]);
    if(!mask || !*mask)return;
    for(int side:{s,1-s})c->grant_immunity(side,ImmunityType::ANOMALY,coverage_all(),*mask,0,
        6040+s,true,EffectScope::ON_STAGE,0,6040+s);
}
R respond(C* c,A a){
    int user=a.int_args[0],s=a.int_args[1],idx=c->roundChoice[user][1];
    if(idx<0 || idx>=5 || c->roundChoice[user][0]!=1)return ok;
    auto& p=c->getPet(user);
    if(p.skills[idx].type==SkillType::Attribute)return ok;
    const bool self=user==s;
    if(self && !swarm66::transformed(c,s))return ok;
    auto& insights=c->getPet(s).on_stage_storage[swarm66::insight];
    bool force=!self && any_int_or(insights)>0 && swarm66::extreme(p,idx,false);
    int t=1-s;
    //
    //
    const auto& actor=c->ws.view_elementalAttributes[user];
    const auto& skill=p.skills[idx].element;
    int n=any_int_or(c->plugin_storage[qi+s]);
    if(n>0 && (self || force || !g_core->same_element(actor,skill))){
        --n;
        c->rule_center_.grant_immune(s,int(ImmunityType::DAMAGE),coverage_all(),0,1,c->roundCount,
            601,true,EffectScope::ON_STAGE,c->on_stage[s],0,601);
    }
    if(n>0 && (self || force || !g_core->native_element(actor,skill))){
        --n;
        g_core->apply_anomaly(c,t,int(AbnormalStatusId::Fear),random_anomaly_duration(),s);
    }
    c->plugin_storage[qi+s]=n;
    if(force)insights=any_int_or(insights)-1;
    return ok;
}
R roster(C* c,A a){
    int s=resolve_owner_from_args(c,a),t=1-s;
    if(c->plugin_storage.count(armed+s))return ok;
    c->plugin_storage[armed+s]=true;
    collect(c,s);
    for(auto st:{State::BATTLE_FIRST_BEFORE_SKILL_HIT,State::BATTLE_SECOND_BEFORE_SKILL_HIT})
        for(int who:{s,t}){
            Effect e(2577,0,who,-1,EffectArgs(std::vector<int>{who,s}),respond);
            auto ce=std::make_unique<ContinuousEffect>(e,st,who,-1,c->roundCount);
            ce->scope_=EffectScope::TEAM;ce->source_id_=25770+s;
            c->register_soulmark_effect(st,who,std::move(ce));
        }
    for(auto kind:{EventType::EVENT_ENTER_STAGE,EventType::EVENT_DAMAGE_IMMUNED,
                   EventType::EVENT_SKILL_ARMOR_RESOLVED,EventType::EVENT_ANOMALY_APPLIED})
        c->event_center_.register_watcher(kind,s,c->roundCount,0,false,
            [s,t](C* b,const BattleEvent& e){
                if(e.type==EventType::EVENT_ENTER_STAGE && e.actor==t)collect(b,s);
                if((e.type==EventType::EVENT_DAMAGE_IMMUNED && e.actor==s && e.damage_kind==int(DamageKind::NORMAL)) ||
                   (e.type==EventType::EVENT_SKILL_ARMOR_RESOLVED && e.target==s && e.blocked &&
                    b->ws.skill_type_view[s]!=int(SkillType::Attribute)))
                    b->plugin_storage[blocked+s]=b->roundCount;
                if(e.type==EventType::EVENT_ANOMALY_APPLIED && e.actor==t && e.target==s && alive(b,s)
                   && any_int_or(b->plugin_storage[window+s],-1)==b->roundCount &&
                   !b->ws.before_hit_anchor_fired && e.amount>=0 && e.amount<64){
                    auto& v=b->plugin_storage[recorded+s];
                    auto old=std::any_cast<uint64_t>(&v);
                    v=(old?*old:uint64_t(0))|(uint64_t(1)<<e.amount);
                    share(b,s);
                }
            },WatcherScope::TEAM,c->watcher_valid_id[s],2577,BattleCallbackCopy::Audited);
    return ok;
}
R enter(C* c,A a){
    int s=resolve_owner_from_args(c,a),t=1-s;
    share(c,s);
    if(any_int_or(c->plugin_storage[blocked+s],-99)==c->roundCount-1){
        c->rule_center_.grant_seal(t,c->on_stage[t],2577,t,SealKind::SEAL_ATTACK,0,2,false,
            EffectScope::ON_STAGE,nullptr,c->round_effect_valid_id[t],false,c->roundCount);
    }else{
        auto& f=c->getPet(t);
        int removed=g_core->clear_stat_boosts_as(c,t,s)>0;
        int shield=f.shield_bank_.total(),broken=0;
        if(shield>0)removed+=g_core->consume_shield(c,t,shield,&broken)>0;
        // 和面板、粉伤结算读同一护罩池。护盾和护罩各计一项。
        if(f.hood_bank_.total()>0){f.hood_bank_.clear();++removed;}
        removed+=g_core->dispel_active_anomalies(c,t)>0;
        if(removed){
            c->getPet(s).on_stage_storage[swarm66::insight]=removed;
            c->rule_center_.grant_seal(s,c->on_stage[s],2577,t,SealKind::SEAL_ATTRIBUTE,0,1,false,
                 EffectScope::ON_STAGE,nullptr,c->round_effect_valid_id[s],false,c->roundCount);
        }
    }
    c->register_damage_effect(DamagePhase::REDUCE_PCT,s,DamageEffectCategory::MITIGATE,
        [s](C* b,int){
            auto& d=b->resolvedDamage;
            if(d.defenderId!=s || !d.isRed || d.isDirect || d.final<=0)return;
            bool reduce=b->ws.preemptive_level[s]<0;
            for(int i=0;i<6;++i)reduce|=b->ability_level(s,i)<0;
            if(reduce)d.reduce_general(50);
        },EffectScope::ON_STAGE,BattleCallbackCopy::Audited);
    return ok;
}
R end(C* c,A a){
    int s=resolve_owner_from_args(c,a),t=1-s;
    bool heal=c->ws.preemptive_level[t]>0;
    for(int i=0;i<6;++i)heal|=c->ability_level(t,i)>0;
    if(heal && c->getPet(s).hp>0)g_core->heal_amount(c,s,resolve_pet_max_hp(c->getPet(s))/3);
    return ok;
}
SOUL_PROGRAM(2577,{
    SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,roster,false,false,SoulScope::ROSTER,true),
    SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,enter,false,false,SoulScope::STAGE,true),
    SoulMarkNodeRef(State::BATTLE_ROUND_END,end,false,false,SoulScope::STAGE,true)})
}
