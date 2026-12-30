// effect_icon 2306. 技能伤害沿用群辉加护口径。见 test/scenario/scenario_10101_add01_void.cpp
#include "pets_a_stage.h"
namespace {
constexpr int lost=23060001;
STATE_DISPLAY(23060001,"黑洞坍缩","int")
// 魂印不是可断的回合效果。攻击盔响应后再挂，连续攻击也能拦截。
// 使用一回合票会让无望深空自断并跳过后续命中效果。
void protect(BattleContext* c,int s){
    if(any_int_or(c->getPet(s).soulmark_storage[lost])) return;
    c->rule_center_.grant_seal(s,c->on_stage[s],2306,1-s,SealKind::SEAL_ATTACK,1,0,true,
        EffectScope::ON_STAGE,[s](BattleContext* b,int,int,bool){
            return !any_int_or(b->getPet(s).soulmark_storage[lost]);
        });
}
EffectResult enter_void(BattleContext* c,const SoulNodeArgs& a){
    const int s=a.owner;
    c->event_center_.register_watcher(EventType::EVENT_SKILL_ARMOR_RESOLVED,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.actor==s && e.amount==2306) protect(b,s);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2306);
    c->event_center_.register_watcher(EventType::EVENT_TAKE_DAMAGE,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.target!=s || e.amount<=0 || (e.damage_kind!=int(DamageKind::NORMAL)
                && e.damage_kind!=int(DamageKind::ATTRIBUTE))) return;
            // 时点一览·额外行动：该阶段的系别伤害不属于技能伤害。
            if(e.state==int(State::BATTLE_FIRST_EXTRA_ACTION) ||
               e.state==int(State::BATTLE_SECOND_EXTRA_ACTION))return;
            b->getPet(s).soulmark_storage[lost]=1;
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2306);
    return EffectResult::kOk;
}
EffectResult growth(BattleContext* c,const SoulNodeArgs& a){
    const int s=a.owner;
    auto& pet=c->getPet(s);
    const auto& row=pet.soulMark.args.owned_int_args;
    long long sum=0;
    for(auto& p:c->seerRobot[s].elfPets) if(p.id>0) sum+=p.numericalBase[NumericalPropertyIndex::HP];
    if(pet.numericalBase[NumericalPropertyIndex::HP]*2LL>=sum) pet.soulmark_storage[lost]=1;
    if(any_int_or(pet.soulmark_storage[lost])) g_core->reduce_max_hp_pct(c,s,a.host_slot,row.at(1),1);
    else {
        // 尤纳斯篇 S1 的上限成长同步增加当前体力。这里不是一次技能回血。
        const int before=pet.numericalBase[NumericalPropertyIndex::HP];
        const int after=g_core->raise_max_hp_pct(c,s,a.host_slot,row.at(0));
        if (pet.hp>0 && after>before) pet.hp+=after-before;
        protect(c,s);
    }
    return EffectResult::kOk;
}
SOUL_PROGRAM(2306,{
    SOUL_NODE(State::OPERATION_ENTER_EXIT_STAGE,&pets_a::on_stage<enter_void>,false,false,SoulScope::STAGE,true),
    SOUL_NODE(State::BATTLE_ROUND_START,&pets_a::on_stage<growth>,false,false,SoulScope::STAGE,true)})
}
