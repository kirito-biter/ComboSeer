// effectIcon 853、1249、2122、2203、2454。使用官方行参原序，2454 仅有通用
// [1,0]，百分数等取 tips。相同口径见 k_death_revenge_family、k459、k_fullhp_immune_family。
// https://wiki.biligame.com/seer/霞冠·星礼
#include "pets_a_stage.h"
#include <primitives/battle_primitives.h>

namespace {
constexpr auto ok = EffectResult::kOk;
using Node = const SoulNodeArgs&;
bool boosted(BattleContext* c,int s) {
    return std::ranges::any_of(c->ability_levels[s],[](int x){return x>0;});
}
bool apply(BattleContext* c,int s,int t,int status,int chance) {
    auto r=g_core->apply_anomaly_checked(c,t,status,random_anomaly_duration(),s,chance,
                                         ChanceSource::SoulMark);
    return r==ApplyAnomalyResult::SUCCESS || r==ApplyAnomalyResult::REPLACED_EXISTING ||
           r==ApplyAnomalyResult::DURATION_EXTENDED;
}

EffectResult ming_enter(BattleContext* c,Node a) {
    const int s=a.owner;
    const auto& db=c->getPet(s).soulMark.args.owned_int_args;
    c->event_center_.register_watcher(EventType::EVENT_TAKE_DAMAGE,s,c->roundCount,0,false,
        [s,threshold=db.at(0)](BattleContext* b,const BattleEvent& e){
            if(e.target==s && e.damage_kind==int(DamageKind::NORMAL) && e.amount>threshold)
                b->getPet(s).soulmark_storage[853]=b->roundCount+1;
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],853);
    return ok;
}
EffectResult ming_reduce(BattleContext* c,Node a) {
    auto& pet=c->getPet(a.owner);
    auto& mem=pet.soulmark_storage;
    if(mem.count(853) && std::any_cast<int>(mem.at(853))==c->roundCount)
        c->ws.damage_reduce_add[a.owner][0]+=pet.soulMark.args.owned_int_args.at(1);
    mem.erase(853);
    return ok;
}
EffectResult ming_defeat(BattleContext* c,Node a) {
    if(c->getPet(a.owner).hp>0 || c->getPet(a.opp).hp<=0) return ok;
    c->getPet(a.opp).hp=c->getPet(a.owner).soulMark.args.owned_int_args.at(2);
    g_core->break_round_effects(c,a.opp);
    g_core->stat_boost_reversal(c,a.opp);
    return ok;
}

EffectResult aixia_start(BattleContext* c,Node a) {
    int s=a.owner,t=a.opp;
    const auto& db=c->getPet(s).soulMark.args.owned_int_args;
    auto& mem=c->getPet(s).on_stage_storage;
    mem.erase(1249);
    if(!boosted(c,t)) mem[1249]=c->roundCount;
    if(!boosted(c,t)) return ok;
    if(g_core->clear_stat_boosts_as(c,t,s)>0) apply(c,s,t,db.at(2),100);
    return ok;
}
EffectResult aixia_order(BattleContext* c,Node a) {
    int s=a.owner;
    const auto& db=c->getPet(s).soulMark.args.owned_int_args;
    auto& mem=c->getPet(s).on_stage_storage;
    if(mem.contains(1249) && std::any_cast<int>(mem.at(1249))==c->roundCount)
        c->ws.preemptive_level[s]+=db.at(3);
    return ok;
}
EffectResult aixia_enter(BattleContext* c,Node a) {
    int s=a.owner;
    auto& mem=c->getPet(s).soulmark_storage;
    if(mem.contains(1249001) && std::any_cast<int>(mem.at(1249001))==c->pipeline_valid_id[s])
        return ok;
    mem[1249001]=c->pipeline_valid_id[s];
    const auto& db=c->getPet(s).soulMark.args.owned_int_args;
    c->register_damage_effect(DamagePhase::AMP,s,DamageEffectCategory::AMP,
        [pct=db.at(0)](BattleContext* b,int side){
            auto& d=b->resolvedDamage;
            if(d.attackerId==side && d.isRed && !d.skip_routine_block && !b->is_second_mover(side)) {
                d.addPct+=pct;
                d.final=d.final*(100+pct)/100;
            }
        });
    c->register_damage_effect(DamagePhase::REDUCE_PCT,s,DamageEffectCategory::MITIGATE,
        [pct=db.at(1)](BattleContext* b,int side){
            auto& d=b->resolvedDamage;
            if(d.defenderId==side && d.isRed && !d.skip_routine_block && b->is_second_mover(side))
                d.reduce_general(pct);
        });
    return ok;
}
EffectResult aixia_end(BattleContext* c,Node a) {
    int s=a.owner,t=a.opp;
    if(c->getPet(s).hp>0) return ok;
    // 先手直接击败时 FSM 可能跳过回合末，死亡时点只补一次。
    auto& mem=c->getPet(s).on_stage_storage;
    if(mem.contains(1249002) && std::any_cast<int>(mem.at(1249002))==c->roundCount) return ok;
    mem[1249002]=c->roundCount;
    bool broken=g_core->break_round_effects(c,t)==BreakResult::SUCCESS;
    int cleared=g_core->clear_stat_boosts_as(c,t,s);
    if(broken || cleared>0) apply(c,s,t,c->getPet(s).soulMark.args.owned_int_args.at(4),100);
    return ok;
}

EffectResult maple_start(BattleContext* c,Node a) {
    int s=a.owner,t=a.opp;
    const auto& db=c->getPet(s).soulMark.args.owned_int_args;
    if(!boosted(c,t)) c->ws.must_crit[s]=true;
    // 词条 319：强化受保护也使消强后烧伤未触发。
    else if(g_core->clear_stat_boosts_as(c,t,s)<=0 ||
            !apply(c,s,t,int(AbnormalStatusId::Burn),db.at(2)))
        g_core->break_round_effects(c,t);
    return ok;
}
EffectResult maple_end(BattleContext* c,Node a) {
    int s=a.owner,t=a.opp;
    const auto& db=c->getPet(s).soulMark.args.owned_int_args;
    if(c->has_any_active_abnormal_status(s) || c->has_any_active_abnormal_status(t)){
        g_core->pp_reduce(c,t,db.at(3));
        if(c->getPet(s).hp>0) g_core->heal_amount(c,s,db.at(4));
    }
    return ok;
}

// 站场回合累计保留。能力视图只在自身这次技能期间改写，发生真实等级变化时不回滚。
struct Eugenic {
    int rounds=0, pink=0;
    bool invert=false;
    std::array<int,6> previous{};
};
Eugenic& growth(BattleContext* c,int s) {
    auto& value=c->getPet(s).soulmark_storage[2203];
    if(!value.has_value()) value=Eugenic{};
    return std::any_cast<Eugenic&>(value);
}
EffectResult infinite_enter(BattleContext* c,Node a) {
    int s=a.owner;
    auto& mem=c->getPet(s).soulmark_storage;
    if(mem.contains(2203001) && std::any_cast<int>(mem.at(2203001))==c->pipeline_valid_id[s])
        return ok;
    mem[2203001]=c->pipeline_valid_id[s];
    growth(c,s).pink=0;
    growth(c,s).invert=false;
    c->register_pink_damage_effect(PinkDamagePhase::REDUCE_EXTRA,s,[](BattleContext* b,int side){
        auto& p=b->resolvedPink;
        int pct=growth(b,side).pink;
        if(p.target==side && pct<0) p.final=p.final*(100+pct)/100;
    });
    c->register_pink_damage_effect(PinkDamagePhase::AMP,s,[](BattleContext* b,int side){
        auto& p=b->resolvedPink;
        int pct=growth(b,side).pink;
        if(p.actor==side && p.target!=side && pct>0) p.final=p.final*(100+pct)/100;
    });
    return ok;
}
EffectResult infinite_start(BattleContext* c,Node a) {
    int s=a.owner;
    auto& x=growth(c,s);
    const auto& db=c->getPet(s).soulMark.args.owned_int_args;
    ++x.rounds;

    x.invert=!boosted(c,s);
    x.pink=0;
    if(std::ranges::none_of(c->ability_levels[s],[](int n){return n<0;})){
        int diff=c->getPet(s).hp-c->getPet(a.opp).hp;
        if(diff<0) x.pink=-db.at(4);
        if(diff>0) x.pink=db.at(5);
    }
    return ok;
}
EffectResult infinite_priority(BattleContext* c,Node a) {
    int s=a.owner;
    const auto& db=c->getPet(s).soulMark.args.owned_int_args;
    c->ws.preemptive_level[s]+=growth(c,s).rounds/db.at(2)*db.at(3);
    return ok;
}
EffectResult infinite_use(BattleContext* c,Node a) {
    int s=a.owner,t=a.opp;
    auto& x=growth(c,s);
    const auto& db=c->getPet(s).soulMark.args.owned_int_args;
    if(c->ws.skill_type_view[s]!=int(SkillType::Attribute))
        c->ws.skill_power_view[s]+=x.rounds/db.at(0)*db.at(1);
    for(int i=0;i<6;++i){
        auto& v=c->ws.view_levels[t][i];
        x.previous[i]=x.invert && v>0 ? v:0;
        if(x.previous[i]) v=-v;
    }
    return ok;
}
EffectResult infinite_restore(BattleContext* c,Node a) {
    auto& x=growth(c,a.owner);
    for(int i=0;i<6;++i){
        auto& v=c->ws.view_levels[a.opp][i];
        if(x.previous[i] && v==-x.previous[i]) v=x.previous[i];
        x.previous[i]=0;
    }
    return ok;
}

bool low_pp(const BattleContext* c) {
    for(int s:{0,1})
        for(const auto& k:c->seerRobot[s].elfPets[c->on_stage[s]].skills)
            if(k.id>0 && k.pp>=0 && k.pp<=1) return true;
    return false;
}
int star_rate(const BattleContext* c){ return low_pp(c)?30:15; }
EffectResult star_enter(BattleContext* c,Node a) {
    int s=a.owner;
    auto& mem=c->getPet(s).soulmark_storage;
    if(mem.contains(2454001) && std::any_cast<int>(mem.at(2454001))==c->pipeline_valid_id[s])
        return ok;
    mem[2454001]=c->pipeline_valid_id[s];
    c->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),0,0,0,true,
        EffectScope::ON_STAGE,0,2454,ImmunityTier::Modern,
        [](const BattleContext* b,int){return low_pp(b);});
    // 通用增伤、通用减伤都进加算槽（Fight Lab《霞冠·星礼》S1），进管线时加、算完撤，双方 PP 实时看。
    for(const auto& [phase,sign]:{std::pair{DamagePhase::GUARD_DETECT,1},std::pair{DamagePhase::DETECT,-1}}){
        c->register_damage_effect(phase,s,DamageEffectCategory::AMP,
            [sign=sign](BattleContext* b,int side){
                const auto& d=b->resolvedDamage;
                if(d.attackerId==side && d.isRed && !d.skip_routine_block)
                    b->ws.damage_add_pct[side]+=sign*star_rate(b);
            });
        c->register_damage_effect(phase,s,DamageEffectCategory::MITIGATE,
            [sign=sign](BattleContext* b,int side){
                const auto& d=b->resolvedDamage;
                if(d.defenderId==side && d.isRed && !d.skip_routine_block)
                    b->ws.damage_reduce_add[side][0]+=sign*star_rate(b);
            });
    }
    return ok;
}
EffectResult star_start(BattleContext* c,Node a) {
    int s=a.owner;
    bool full=std::ranges::all_of(c->ability_levels[s],[](int n){return n>0;});
    c->getPet(s).on_stage_storage[2454]=std::pair{c->roundCount,full};
    if(full)
        c->grant_immunity(s,ImmunityType::STAT_CLEAR,coverage_all(),0,1,0,false,EffectScope::ON_STAGE,0,2454);
    else for(int i=0;i<6;++i) g_core->stat_change(c,s,i,1);
    return ok;
}
// 死后补位可能发生在回合首之后。只有实际经历这一回合开场的精灵才享有条件分支。
bool star_branch(BattleContext* c,int s,bool full){
    const auto& mem=c->getPet(s).on_stage_storage;
    return mem.contains(2454) && std::any_cast<std::pair<int,bool>>(mem.at(2454))==
        std::pair{c->roundCount,full};
}
EffectResult star_attack(BattleContext* c,Node a) {
    if(star_branch(c,a.owner,true) &&
       c->ws.skill_type_view[a.owner]!=int(SkillType::Attribute)){
        g_core->break_round_effects(c,a.opp);
        g_core->transfer_stat_boosts_as(c,a.opp,a.owner,a.owner);
    }
    return ok;
}
EffectResult star_end(BattleContext* c,Node a) {
    auto& pet=c->getPet(a.owner);
    if(pet.hp>0){
        g_core->heal_amount(c,a.owner,resolve_pet_max_hp(pet)*star_rate(c)/100);
        if(star_branch(c,a.owner,false)) g_core->pp_restore(c,a.owner,1,false);
    }
    return ok;
}

#define ENTER(fn) SOUL_NODE(State::OPERATION_ENTER_EXIT_STAGE,&pets_a::on_stage<fn>,false,true,SoulScope::STAGE,true)
#define AT(when,fn) SOUL_NODE(State::BATTLE_##when,&pets_a::on_stage<fn>,false,false,SoulScope::STAGE,true)
#define BOTH(when,fn) AT(FIRST_##when,fn),AT(SECOND_##when,fn)
SOUL_PROGRAM(853,{ENTER(ming_enter),AT(ROUND_START,ming_reduce),AT(AFTER_DEFEATED,ming_defeat)})
SOUL_PROGRAM(1249,{ENTER(aixia_enter),AT(ROUND_START,aixia_start),AT(FIRST_MOVE_RIGHT,aixia_order),AT(ROUND_END,aixia_end),AT(DEFEAT_STATUS,aixia_end)})
SOUL_PROGRAM(2122,{AT(ROUND_START,maple_start),AT(ROUND_END,maple_end)})
SOUL_PROGRAM(2203,{ENTER(infinite_enter),AT(ROUND_START,infinite_start),AT(FIRST_MOVE_RIGHT,infinite_priority),
                   BOTH(ON_SKILL_HIT,infinite_use),BOTH(AFTER_ACTION,infinite_restore)})
SOUL_PROGRAM(2454,{ENTER(star_enter),AT(ROUND_START,star_start),
                   BOTH(ON_SKILL_HIT,star_attack),AT(ROUND_END,star_end)})
#undef BOTH
#undef AT
#undef ENTER
} // namespace
