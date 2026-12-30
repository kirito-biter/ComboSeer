// effectIcon 1487/2375、1942/2304。伙伴条目单独注册，基础条目只在未开启时使用。
// effectDes 352 超频。https://wiki.biligame.com/seer/伽玛星魂
//
#include "pets_a_stage.h"
#include "../moves_lib/add09_carrier.h"
#include <primitives/battle_primitives.h>

namespace {
using Node=const SoulNodeArgs&;
constexpr auto ok=EffectResult::kOk;
constexpr int clocked=int(AbnormalStatusId::Overclock);
struct Gamma {
    int visit=-1, used=0, protection=0, compare=0;
    bool armed=false;
    bool fallen=false;   // 归零时还没有超频，或被直接降为 0；之后再受伤害才能免死
};
Gamma& gamma_state(BattleContext* c,int s) {
    auto& p=c->getPet(s);
    auto& entry=p.soulmark_storage[p.soulMark.id];
    if (!entry.has_value()) entry=Gamma{};
    return std::any_cast<Gamma&>(entry);
}

void guard(BattleContext* c,int s) {
    auto& state=gamma_state(c,s);
    const auto& mark=c->getPet(s).soulMark;
    const bool enhanced=mark.id==2375;
    if(!enhanced && state.used>=mark.args.owned_int_args.at(0)) return;
    ++state.used;
    state.armed=true;
    state.protection=c->grant_immunity(s,ImmunityType::STAT_DROP,coverage_all(),0,
        enhanced?0:1,0,false,EffectScope::ON_STAGE,0,mark.id);
}
EffectResult gamma_enter(BattleContext* c,Node a) {
    int s=a.owner;
    auto& state=gamma_state(c,s);
    if(state.visit==c->pipeline_valid_id[s]) return ok;
    state.visit=c->pipeline_valid_id[s];
    state.armed=false;
    state.compare=0;
    guard(c,s);
    bool enhanced=c->getPet(s).soulMark.id==2375;
    c->register_damage_effect(DamagePhase::BLOCK,s,DamageEffectCategory::BLOCK,
        [enhanced,first=c->roundCount](BattleContext* b,int side){
            auto& d=b->resolvedDamage;
            if(d.defenderId!=side || !d.isCrit || !d.isRed || d.skip_routine_block ||
               d.final<=0 || b->ws.attack_credential[d.attackerId].ignore_attack_immunity) return;
            auto& x=gamma_state(b,side);
            if(!x.armed || (!enhanced && b->roundCount!=first)) return;
            d.final=0;
            if(enhanced){
                x.armed=false;
                x.fallen=b->getPet(side).hp<=0;   // 这一击红伤前就已归零：暴击跳伽玛
                b->revoke_immunity(side,x.protection);
                g_core->dispel_active_anomalies(b,side);
                // 伽玛篇 S2、异常状态表 66：超频是赋给本人的附属状态，不接受全免判定。
                g_core->apply_anomaly_raw(b,side,clocked,3,side);
            }
        });
    if(enhanced) g_core->register_death_interceptor(c,DeathInterceptor{
        23750+s,s,false,[s](BattleContext* b,int side,int slot,int,DefeatCause cause){
            if(side!=s || b->on_stage[s]!=slot || cause!=DefeatCause::DAMAGE ||
               !onstage_has_soul_mark(b,s,2375) || !g_core->has_active_anomaly(b,s,clocked) || gamma_state(b,s).fallen) return false;
            b->getPet(s).hp=1;
            for(int i=0;i<=kOfficialAbnormalStatusMaxId;++i)
                if(i!=clocked && g_core->has_active_anomaly(b,s,i)) g_core->cure_anomalies(b,s,&i,1);
            return true;
        }});
    return ok;
}
EffectResult gamma_start(BattleContext* c,Node a) {
    int s=a.owner,t=a.opp;
    gamma_state(c,s).compare=c->getPet(s).hp-c->getPet(t).hp;
    gamma_state(c,s).fallen=false;
    if(c->getPet(s).soulMark.id!=2375) return ok;
    // 与 switch_rules.h 同口径，非内联异常查询走 CoreApi。
    bool locked=c->rule_center_.is_switch_locked(s,c->roundCount);
    for(int i=0;i<=kOfficialAbnormalStatusMaxId;++i)
        if(abnormal_status_blocks_active_switch(AbnormalStatusId(i)) && g_core->has_active_anomaly(c,s,i))
            locked=true;
    if(locked){
        guard(c,s);
        for(int i=0;i<=kOfficialAbnormalStatusMaxId;++i){
            if(!g_core->has_active_anomaly(c,s,i)) continue;
            int remaining=g_core->get_abnormal_status_end_round(c,s,i)-c->roundCount;
            if(remaining>0) g_core->apply_anomaly(c,t,i,remaining,s);
            g_core->cure_anomalies(c,s,&i,1);
        }
    }
    return ok;
}
EffectResult gamma_priority(BattleContext* c,Node a) {
    int s=a.owner,slot=c->roundChoice[s][1];
    if(gamma_state(c,s).compare<0 && c->roundChoice[s][0]==1 && slot>=0 && slot<5 &&
       c->getPet(s).skills[slot].type!=SkillType::Attribute){
        auto& m=c->getPet(s).soulMark;
        c->ws.preemptive_level[s]+=m.id==2375?1:m.args.owned_int_args.at(1);
    }
    return ok;
}
bool attack(BattleContext* c,int s) {
    return c->skill_use_seq[s]>c->ws.skill_use_seq_round_start[s] &&
        c->ws.skill_type_view[s]!=int(SkillType::Attribute);
}
void fear(BattleContext* c,int s,int chance) {
    auto r=g_core->apply_anomaly_checked(c,1-s,int(AbnormalStatusId::Fear),
        random_anomaly_duration(),s,chance,ChanceSource::SoulMark);
    if(!anomaly_triggered(r)) g_core->break_round_effects(c,1-s);
}
EffectResult gamma_hit(BattleContext* c,Node a){
    int s=a.owner,t=a.opp;
    if(!attack(c,s)) return ok;
    const auto& mark=c->getPet(s).soulMark;
    auto cmp=gamma_state(c,s).compare;
    int gap=std::abs(c->getPet(s).hp-c->getPet(t).hp);
    if(cmp<0 && gap>0 && mark.id==1487) g_core->deal_pink_damage(c,t,gap,DamageKind::FIXED,s);
    if(cmp>0 && mark.id==1487) fear(c,s,mark.args.owned_int_args.at(2));
    return ok;
}
EffectResult gamma_after(BattleContext* c,Node a) {
    if(attack(c,a.owner) && gamma_state(c,a.owner).compare>0) fear(c,a.owner,100);
    return ok;
}
EffectResult gamma_partner_enter(BattleContext* c,Node a) {
    if(gamma_state(c,a.owner).visit==c->pipeline_valid_id[a.owner]) return ok;
    gamma_enter(c,a);
    int s=a.owner;
    c->event_center_.register_watcher(EventType::EVENT_SKILL_USED,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e) {
            if(e.actor!=s || e.used_attribute || gamma_state(b,s).compare>=0) return;
            int gap=std::abs(b->getPet(s).hp-b->getPet(1-s).hp);
            if(gap>0) g_core->deal_true_damage(b,1-s,gap*70/100,s);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2375);
    // 降为 0 不是致死伤害，不免死；归零后又受到伤害则照常免死（Fight Lab《伽玛星魂》S2、S3）。
    for(auto type:{EventType::EVENT_HP_TO_ZERO,EventType::EVENT_HP_EXHAUSTED})
        c->event_center_.register_watcher(type,s,c->roundCount,0,false,
            [s](BattleContext* b,const BattleEvent& e) {
                if(e.target!=s || (e.slot>=0 && e.slot!=b->on_stage[s])) return;
                if(e.type==EventType::EVENT_HP_TO_ZERO) {
                    if(!e.blocked) gamma_state(b,s).fallen=true;
                } else if(g_core->has_active_anomaly(b,s,clocked)) gamma_state(b,s).fallen=false;
            },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2375);
    return ok;
}

double factor(BattleContext* b,int attacker) {
    const auto& x=b->getPet(attacker);
    const auto& y=b->getPet(1-attacker);
    return std::clamp(g_core->restraint_multiplier(x.elementalAttributes.data(),
                                                   y.elementalAttributes.data()),1.0,2.0);
}
EffectResult jet_enter(BattleContext* c,Node a) {
    int s=a.owner;
    auto& mem=c->getPet(s).soulmark_storage;
    if(mem.contains(2304001) && std::any_cast<int>(mem.at(2304001))==c->pipeline_valid_id[s])
        return ok;
    mem[2304001]=c->pipeline_valid_id[s];
    c->register_damage_effect(DamagePhase::AMP_EXTRA,s,DamageEffectCategory::AMP,
        [](BattleContext* b,int side){
            auto& d=b->resolvedDamage;
            if(d.attackerId==side) d.final=int(d.final*factor(b,1-side));
        });
    c->register_damage_effect(DamagePhase::REDUCE_PCT,s,DamageEffectCategory::MITIGATE,
        [](BattleContext* b,int side){
            auto& d=b->resolvedDamage;
            if(d.defenderId==side) d.final=int(d.final/factor(b,side));
        });
    c->register_pink_damage_effect(PinkDamagePhase::AMP,s,[](BattleContext* b,int side){
        auto& d=b->resolvedPink;
        if(d.actor==side && d.target!=side) d.final=int(d.final*factor(b,1-side));
    });
    c->register_pink_damage_effect(PinkDamagePhase::REDUCE_EXTRA,s,[](BattleContext* b,int side){
        auto& d=b->resolvedPink;
        if(d.target==side) d.final=int(d.final/factor(b,side));
    });
    return ok;
}
EffectResult jet_start(BattleContext* c,Node a) {
    int s=a.owner,t=a.opp;
    auto& pet=c->getPet(s);
    const auto& db=pet.soulMark.args.owned_int_args;
    int missed=0;
    auto sum=[c](int side,int first){
        // 杰特洛篇 T20–21：三组比较取面板，不乘能力等级。
        auto stat=[&](int k){return c->ws.battle_attrs[side][NumericalPropertyIndex(k)];};
        // 4358-jieteluo.mjs:154 的体速组取面板体力，受伤不会降低这一项。
        return stat(first)+(first==4?resolve_pet_max_hp(c->getPet(side)):stat(first+1));
    };
    for(int first:{4,0,2}){
        if(sum(s,first)>=sum(t,first)){ ++missed; continue; }
        bool any=false;
        for(int i:{first,first+1})
            any |= g_core->stat_drop(c,t,i,1,s)==StatDropResult::SUCCESS;
        if(!any) ++missed;
    }
    pet.on_stage_storage[2304002]=std::pair{c->roundCount,missed};
    if(missed==db.at(4)){
        g_core->break_round_effects(c,t);
        if(pet.soulMark.id==2304){
            std::array<int,5> before{};
            for(int i=0;i<5;++i) before[i]=c->getPet(t).skills[i].pp;
            g_core->pp_reduce(c,t,db.at(5));
            for(int i=0;i<5;++i){
                int taken=before[i]-c->getPet(t).skills[i].pp;
                if(taken>0) g_core->pp_restore_points(c,s,i,taken);
            }
        }
    }
    return ok;
}
EffectResult jet_priority(BattleContext* c,Node a) {
    auto& p=c->getPet(a.owner);
    const auto& mem=p.on_stage_storage;
    if(!mem.contains(2304002)) return ok;
    const auto [round,n]=std::any_cast<std::pair<int,int>>(mem.at(2304002));
    if(round!=c->roundCount) return ok;
    const auto& db=p.soulMark.args.owned_int_args;
    if(n>=db.at(2)) c->ws.preemptive_level[a.owner]+=db.at(3)*(p.soulMark.id==2304?n:1);
    return ok;
}
EffectResult jet_end(BattleContext* c,Node a) {
    auto& p=c->getPet(a.owner);
    const auto& mem=p.on_stage_storage;
    if(!mem.contains(2304002)) return ok;
    const auto [round,n]=std::any_cast<std::pair<int,int>>(mem.at(2304002));
    if(round!=c->roundCount) return ok;
    const auto& db=p.soulMark.args.owned_int_args;
    if(n>=db.at(0) && p.hp>0){
        int hp=resolve_pet_max_hp(p);
        g_core->heal_amount(c,a.owner,p.soulMark.id==2304?hp*db.at(1)*n/100:hp/db.at(1));
    }
    return ok;
}

#define ENTER(fn) SOUL_NODE(State::OPERATION_ENTER_EXIT_STAGE,&pets_a::on_stage<fn>,false,true,SoulScope::STAGE,true)
#define AT(when,fn) SOUL_NODE(State::BATTLE_##when,&pets_a::on_stage<fn>,false,false,SoulScope::STAGE,true)
#define BOTH(when,fn) AT(FIRST_##when,fn),AT(SECOND_##when,fn)
SOUL_PROGRAM(1487,{ENTER(gamma_enter),AT(ROUND_START,gamma_start),
                   AT(FIRST_MOVE_RIGHT,gamma_priority),BOTH(ON_SKILL_HIT,gamma_hit)})
SOUL_PROGRAM(2375,{ENTER(gamma_partner_enter),AT(ROUND_START,gamma_start),
                   AT(FIRST_MOVE_RIGHT,gamma_priority),BOTH(AFTER_ACTION,gamma_after)})
SOUL_PROGRAM(1942,{ENTER(jet_enter),AT(ROUND_START,jet_start),AT(FIRST_MOVE_RIGHT,jet_priority),AT(ROUND_END,jet_end)})
SOUL_PROGRAM(2304,{ENTER(jet_enter),AT(ROUND_START,jet_start),AT(FIRST_MOVE_RIGHT,jet_priority),AT(ROUND_END,jet_end)})
#undef BOTH
#undef AT
#undef ENTER
} // namespace
