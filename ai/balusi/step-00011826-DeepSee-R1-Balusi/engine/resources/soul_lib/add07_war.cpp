// effect_icon 1171. HP damage after shield, as for 1164. See scenario 10701.
#include "common.h"
#include <primitives/battle_primitives.h>
namespace {
constexpr int blessed=117101, guard=117102, damage=117103, used=117104;
EffectResult after(BattleContext*,const EffectArgs&);
// Cap the final matchup after the attacking move's own adjustment (e.g.
// 2110 Future Link). SKILL_USED is too early to see that adjustment.
EffectResult cap(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],t=1-s;
    if(!onstage_has_soul_mark(c,s,1171))return EffectResult::kOk;
    auto& w=c->ws;
    double& v=w.restraint_view[t];
    double natural=v<0?g_core->restraint_multiplier(w.skill_element_view[t],w.view_elementalAttributes[s]):v;
    if(natural>2)v=2;
    return EffectResult::kOk;
}
EffectResult enter(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);
    c->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),0,0,0,true,EffectScope::ON_STAGE,0,1171);
    // Only the mover's action bucket executes. Keep the target-side hook across
    // switches, and resolve the defender at the time the attack finishes.
    if(c->getPet(s).soulmark_storage.try_emplace(117105,true).second){
        for(auto st:{State::BATTLE_FIRST_SKILL_EFFECT,State::BATTLE_SECOND_SKILL_EFFECT}){
            Effect e(1171,0,1-s,-1,EffectArgs(std::vector<int>{s,1-s}),cap);
            auto ce=std::make_unique<ContinuousEffect>(e,st,1-s,-1,c->roundCount);
            ce->scope_=EffectScope::TEAM;
            ce->source_id_=1171;
            c->passive_effects.register_effect(st,1-s,std::move(ce),c->round_effect_valid_id[1-s]);
        }
        for(auto st:{State::BATTLE_FIRST_ACTION_END,State::BATTLE_SECOND_ACTION_END}){
            Effect e(1171,0,1-s,-1,EffectArgs(std::vector<int>{s,1-s}),after);
            auto ce=std::make_unique<ContinuousEffect>(e,st,1-s,-1,c->roundCount);
            ce->scope_=EffectScope::TEAM;
            ce->source_id_=1171;
            c->register_soulmark_effect(st,1-s,std::move(ce));
        }
    }
    c->event_center_.register_watcher(EventType::EVENT_SKILL_USED,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.actor==1-s && !e.used_attribute){
                auto& mem=b->getPet(s).on_stage_storage;
                mem[used]=b->roundCount;
                mem[damage]=0;
            }
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],1171);
    c->event_center_.register_watcher(EventType::EVENT_TAKE_DAMAGE,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.target!=s)return;
            auto& p=b->getPet(s);
            if(e.damage_kind==int(DamageKind::NORMAL))p.on_stage_storage[damage]=e.amount;
            if(p.hp>0)return;
            // 英卡洛斯篇 S5、实机表末行。祝福仅触发一次，保护延续到本回合结束。
            const auto it=p.soulmark_storage.find(blessed);
            const bool first=it==p.soulmark_storage.end();
            if(!first && any_int_or(it->second,-1)!=b->roundCount)return;
            int hp=resolve_pet_max_hp(p)/2;
            if(first)p.soulmark_storage[blessed]=b->roundCount;
            g_core->revive_pet(b,s,b->on_stage[s],hp);
            if(!first || p.hp<=0)return;
            g_core->deal_pink_damage(b,1-s,hp,DamageKind::PERCENT_VALUE,s);
            g_core->clear_stat_boosts(b,1-s);
            g_core->break_round_effects(b,1-s);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],1171);
    return EffectResult::kOk;
}
EffectResult start(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);
    c->add_resist_boost(s,c->on_stage[s],BattleContext::ResistLayer::SoulMark,0,15,15);
    auto& mem=c->getPet(s).on_stage_storage;
    if(mem.count(guard) && any_int_or(mem.at(guard))==c->roundCount)c->ws.damage_reduce_add[s][0]+=50;
    return EffectResult::kOk;
}
EffectResult after(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a),t=1-s;
    if(!onstage_has_soul_mark(c,s,1171))return EffectResult::kOk;
    auto& mem=c->getPet(s).on_stage_storage;
    if(!mem.count(used) || any_int_or(mem.at(used))!=c->roundCount)return EffectResult::kOk;
    mem.erase(used);
    // 战之狂热 S4-1，3586-inkalos 的 afterHit：未命中没有受击。
    // 命中而被护盾全额吸收时仍保留零伤害分支。
    if(c->ws.skill_exec_result[t]==SkillExecResult::SKILL_INVALID)return EffectResult::kOk;
    int n=any_int_or(mem[damage]);
    if(n==280)return EffectResult::kOk;
    int slots[]={0,1,2,3,4,5};
    for(int i=0;i<3;++i){
        std::swap(slots[i],slots[choose_soul_range(*c,1171,i,s,t,i,5)]);
        if(n<280)g_core->stat_change(c,s,slots[i],1);
        else g_core->stat_drop(c,t,slots[i],1,s);
    }
    if(n>280)mem[guard]=c->roundCount+1;
    else {
        // 战之狂热篇 S4-1，不从已清空和无限 PP 槽抽样。
        std::vector<ChanceOption> live;
        for(int i=0;i<5;++i)if(c->getPet(t).skills[i].pp>0)live.push_back({i,1});
        if(!live.empty())g_core->pp_zero_slot(c,t,choose_soul_slot(*c,1171,3,s,t,live),s);
    }
    return EffectResult::kOk;
}
}
SOUL_PROGRAM(1171,{SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,&enter,false,false),
 SoulMarkNodeRef(State::BATTLE_ROUND_START,&start)})
