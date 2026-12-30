// effect_icon 1315，死亡、红伤落地和下一轮分开处理。见 scenario_10104_add01_forest.cpp
#include "pets_a_stage.h"
#include "../absorb.h"
namespace {
constexpr int reborn=13150100, critical=13150101;
STATE_DISPLAY(13150100,"玛洛迪斯已重生","int")
STATE_DISPLAY(13150101,"玛洛迪斯必暴回合","int")
EffectResult forest_enter(BattleContext* c,const SoulNodeArgs& a){
    const int s=a.owner;
    c->event_center_.register_watcher(EventType::EVENT_DEATH,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.target!=s || e.slot!=b->on_stage[s]) return;
            auto& p=b->getPet(s);
            const auto& r=p.soulMark.args.owned_int_args;
            auto& count=p.soulmark_storage[reborn];
            if(any_int_or(count)<r.at(1) && roll_soul_percent(*b,1315,0,s,s,r.at(0))
               && g_core->revive_pet(b,s,e.slot,p.numericalBase[NumericalPropertyIndex::HP])>0){
                count=any_int_or(count)+1;
                // 玛洛迪斯 S1-1，重生同时恢复全槽 PP。
                for(int i=0;i<5;++i)g_core->pp_restore_slot(b,s,e.slot,i);
                g_core->clear_stat_boosts_as(b,1-s,s);
                g_core->break_round_effects(b,1-s);
            }else{
                // 死后独立留在被封精灵身上。己方补位保留，对手换人清除。
                b->rule_center_.grant_seal(1-s,b->on_stage[1-s],1315,1-s,SealKind::SEAL_ATTRIBUTE,0,r.at(2),
                    false,EffectScope::ON_STAGE,nullptr,0,false,b->roundCount+1);
            }
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],1315);
    // S2：攻击落空也按零伤害处理。属性技能无效不算攻击。
    c->event_center_.register_watcher(EventType::EVENT_SKILL_INVALID,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.actor==s && b->ws.skill_type_view[s]!=int(SkillType::Attribute))
                b->getPet(s).on_stage_storage[critical]=b->roundCount+1;
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],1315);
    c->event_center_.register_watcher(EventType::EVENT_TAKE_DAMAGE,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.actor!=s || e.target!=1-s || e.damage_kind!=int(DamageKind::NORMAL) || e.amount<=0) return;
            auto& p=b->getPet(s);
            const auto& r=p.soulMark.args.owned_int_args;
            if(e.amount>r.at(3)){
                // S2，300点固定吸取，35%固定抗性只减伤至195。
                absorb_hp::take(b,s,1-s,r.at(4),DamageKind::FIXED);
            }else if(e.amount<r.at(5)) p.on_stage_storage[critical]=b->roundCount+1;
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],1315);
    return EffectResult::kOk;
}
EffectResult forest_start(BattleContext* c,const SoulNodeArgs& a){
    auto& mem=c->getPet(a.owner).on_stage_storage;
    if(mem.contains(critical) && any_int_or(mem.at(critical))==c->roundCount)
        c->ws.must_crit[a.owner]=true;
    return EffectResult::kOk;
}
SOUL_PROGRAM(1315,{
    SOUL_NODE(State::OPERATION_ENTER_EXIT_STAGE,&pets_a::on_stage<forest_enter>,false,false,SoulScope::STAGE,true),
    SOUL_NODE(State::BATTLE_ROUND_START,&pets_a::on_stage<forest_start>,false,false,SoulScope::STAGE,true)})
}
