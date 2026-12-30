// Unity effectInfo 529/1784/1800/1802/2025/2026/2192/2302/2349/2391/2392。
// 行参见 moves 的对应切片。先制走 j4 选择期，伤害次数按段结算。
// https://wiki.biligame.com/seer/涂蝶 及 effectDes 420–426。
#include "common.h"
#include "add01_tree.h"
#include "counted_damage.h"
#include "../tudie_runtime.h"
#include <primitives/battle_primitives.h>

namespace {
constexpr auto ok = EffectResult::kOk;

template<int Id>
EffectResult priority(BattleContext* c, const EffectArgs& args) {
    const int s = args.int_args[0], t = 1-s;
    int bonus = 0;
    if constexpr (Id == 2025) bonus = !c->has_any_active_abnormal_status(s);
    if constexpr (Id == 2192)
        bonus = std::ranges::none_of(c->ability_levels[s], [](int n){return n>0;});
    if constexpr (Id == 2302)
        for (const auto& skill : c->getPet(t).skills)
            bonus += skill.id > 0 && skill.pp >= 0 && skill.pp < 3;
    if constexpr (Id == 2349)
        if (std::ranges::any_of(c->ability_levels[t], [](int n){return n<0;})) bonus = 3;
    c->ws.preemptive_level[s] += bonus;
    return ok;
}

EffectResult own_status(BattleContext* ctx, const EffectArgs& a) {
    EFFECT_ARG_GUARD(a.int_count >= 4, 2026, a, "概率、异常");
    const auto* v = a.int_args;
    if (!ctx->has_any_active_abnormal_status(v[1]))
        g_core->apply_anomaly_checked(ctx, v[0], v[3], random_anomaly_duration(),
                                     v[0], v[2], ChanceSource::Skill);
    return ok;
}

EffectResult swap_ratio(BattleContext* c, const EffectArgs& a) {
    const int s = a.int_args[0], t = 1-s;
    auto& x = c->getPet(s).hp;
    auto& y = c->getPet(t).hp;
    if (x <= 0 || y <= 0) return ok;
    const int lhs = max_hp_of(c,s), rhs = max_hp_of(c,t);
    // 对调不是回血或伤害。按原始分数同时换算，避免先转成整数百分比丢精度。
    const auto old = x;
    x = std::clamp<int>(1LL*y*lhs/rhs, 1, lhs);
    y = std::clamp<int>(1LL*old*rhs/lhs, 1, rhs);
    return ok;
}

// 对手用技能即获得一张非暴击免伤票，暴击不耗票。窗口可断，已获得的票随下场失效。
EffectResult watch_use(BattleContext* c, const EffectArgs& a) {
    int s = a.int_args[0];
    c->event_center_.register_watcher(EventType::EVENT_SKILL_USED,s,c->roundCount,1,false,
        [s,epoch=c->round_effect_valid_id[s]](BattleContext* b, const BattleEvent& ev) {
            if (b->round_effect_valid_id[s]!=epoch || ev.actor != 1-s) return;
            if (!counted_damage::arm(b,s,1784,1,0)) return;
            b->register_damage_effect(DamagePhase::BLOCK,s,DamageEffectCategory::BLOCK,
                [](BattleContext* ctx,int owner) {
                    auto& d=ctx->resolvedDamage;
                    if (d.defenderId!=owner || !d.isRed || d.skip_routine_block ||
                        d.isCrit || d.final<=0) return;
                    auto* charge=counted_damage::pending(ctx,owner,1784);
                    if (!charge) return;
                    --charge->first;
                    if (!ctx->ws.attack_credential[d.attackerId].ignore_attack_immunity) d.final=0;
                },EffectScope::ON_STAGE,BattleCallbackCopy::Audited);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],1784);
    return ok;
}

EffectResult guard_window(BattleContext* ctx,const EffectArgs& a) {
    EFFECT_ARG_GUARD(a.int_count>=3,1784,a,"回合数");
    int s=a.int_args[0];
    // 伽玛篇 M1-4 明列一回合也顺延。已拿到的次数免伤不随回合窗撤销。
    auto install=ctx->is_second_mover(s)?register_next_rounds_effect:register_round_effect;
    int start=install(ctx,State::BATTLE_ROUND_START,s,1784,a.int_args[2],
                                    {s,1-s},watch_use);
    if (start==ctx->roundCount) watch_use(ctx,a);
    return ok;
}

EffectResult flower(BattleContext* ctx,const EffectArgs& a) {
    EFFECT_ARG_GUARD(a.int_count>=6,1800,a,"减伤和吸取切片");
    auto v=a.int_args;
    const int s=v[0], t=v[1];
    int layers=0, alive=0;
    for (const auto& m:ctx->getPet(s).marks) if(m.name=="群芳加护") layers=m.count;
    for (int i=0;i<6;++i) {
        auto& pet=ctx->seerRobot[s].elfPets[i];
        if (i!=ctx->on_stage[s] && !ctx->is_vanished(s,i) && pet.id>0 && pet.hp>0) ++alive;
    }
    const int reduce=std::min(100,alive*(v[2]+layers*v[3]));
    if (reduce>0 && counted_damage::arm(ctx,s,1800,1,reduce))
        ctx->register_pink_damage_effect(PinkDamagePhase::REDUCE_EXTRA,s,
            [](BattleContext* b,int owner) {
                auto& p=b->resolvedPink;
                if (p.target!=owner || p.final<=0) return;
                auto* charge=counted_damage::pending(b,owner,1800);
                if (!charge) return;
                --charge->first;
                p.final=p.final*(100-charge->second)/100;
            },EffectScope::ON_STAGE,BattleCallbackCopy::Audited);
    int amount=g_core->count_dead(ctx,s,DeadScope::OFF_FIELD)*(v[4]+layers*v[5]);
    if (amount>0) (void)g_core->drain_hp_amount(ctx,s,t,amount);
    return ok;
}

// 携带时即开始记账，首次出招也能读到上一回合。按精灵存，换人不继承。
constexpr int history=18020001;
void watch_damage(BattleContext* c,int s,int,int id) {
    constexpr int armed=18020002;
    if (!c->plugin_storage.emplace(armed+s,true).second) return;
    c->event_center_.register_watcher(EventType::EVENT_TAKE_DAMAGE,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if (e.target!=s || e.damage_kind!=int(DamageKind::NORMAL) || e.amount<=0) return;
            auto& value=b->getPet(s).soulmark_storage[history];
            using Log=std::array<int,4>;
            if (!value.has_value()) value=Log{};
            auto& h=std::any_cast<Log&>(value);
            const int i=(b->roundCount%2)*2;
            if (h[i]!=b->roundCount) { h[i]=b->roundCount; h[i+1]=0; }
            h[i+1]+=e.amount;
        },WatcherScope::TEAM,0,id);
}

EffectResult last_cap(BattleContext* ctx,const EffectArgs& a) {
    EFFECT_ARG_GUARD(a.int_count>=3,1802,a,"次数");
    int s=a.int_args[0];
    auto& log=ctx->getPet(s).soulmark_storage;
    if(ctx->roundCount==0 || !log.count(history)) return ok;
    auto& h=std::any_cast<std::array<int,4>&>(log.at(history));
    int i=((ctx->roundCount-1)%2)*2;
    if(h[i]!=ctx->roundCount-1 || h[i+1]<=0) return ok;
    ctx->register_damage_effect(DamagePhase::CAP,s,DamageEffectCategory::MITIGATE,
        [limit=h[i+1],left=a.int_args[2]](BattleContext* b,int owner) mutable {
            auto& d=b->resolvedDamage;
            if(left<=0 || d.defenderId!=owner || !d.isRed || d.skip_routine_block || d.final<=0) return;
            --left;
            if(!b->ws.attack_credential[d.attackerId].ignore_damage_limit)
                d.final=std::min(d.final,limit);
        });
    return ok;
}

EffectResult dye(BattleContext* ctx,const EffectArgs& a) {
    constexpr int colors[]={tudie::kWuMu,tudie::kWhite,tudie::kRed,tudie::kBlue,
                            tudie::kYellow,tudie::kBlack};
    auto v=a.int_args;
    EFFECT_ARG_GUARD(a.int_count>=4 && (v[2]==0 || v[2]==1) && v[3]>0 && v[3]<6,
                     2391,a,"阵营及幕颜色");
    tudie::dye_curtain(ctx->plugin_storage,v[v[2]],colors[v[3]],ctx->roundCount);
    return ok;
}

EffectResult after_action(BattleContext* c,const EffectArgs& a) {
    const int s=a.int_args[0];
    const auto count=std::ranges::count_if(c->extra_spirits[s],[](const ExtraSpirit& e){
        return e.source_effect_id==2392 && e.state==ExtraSpiritState::ALIVE;
    });
    for(int i=0;i<count && c->getPet(1-s).hp>0;++i) g_core->deal_true_damage(c,1-s,200,s);
    return ok;
}

void arm_summon(BattleContext* c,int s,int,int id) {
    constexpr int armed=48610400;
    if(!c->plugin_storage.emplace(armed+s,true).second) return;
    for(auto st:{State::BATTLE_FIRST_AFTER_ACTION_END,State::BATTLE_SECOND_AFTER_ACTION_END}){
        Effect e(id,0,s,-1,EffectArgs(std::vector<int>{s}),after_action);
        auto ce=std::make_unique<ContinuousEffect>(e,st,s,-1,c->roundCount);
        ce->source_id_=id;
        ce->scope_=EffectScope::TEAM;
        c->register_skill_effect(st,s,std::move(ce));
    }
    for(auto type:{EventType::EVENT_SWAP,EventType::EVENT_DEATH})
        c->event_center_.register_watcher(type,s,c->roundCount,0,false,
            [s](BattleContext* b,const BattleEvent& e){
                const bool death=e.type==EventType::EVENT_DEATH;
                if((death?e.target:e.actor)!=s) return;
                for(auto& spirit:b->extra_spirits[s])
                    if(spirit.source_effect_id==2392 &&
                       (death?e.slot==spirit.linked_slot:b->on_stage[s]!=spirit.linked_slot))
                        spirit.state=ExtraSpiritState::VANISHED;
            },WatcherScope::TEAM);
}

EffectResult summon(BattleContext* c,const EffectArgs& a) {
    constexpr int rgb=(1<<tudie::kRed)|(1<<tudie::kBlue)|(1<<tudie::kYellow);
    int s=a.int_args[0];
    if((tudie::seen_colors(c->plugin_storage,s)&rgb)==rgb)
        c->extra_spirits[s].push_back({222,ExtraSpiritState::ALIVE,2392,s,c->on_stage[s]});
    return ok;
}

// effectInfo[2190].param[0] = 26，param_type[26] 的第 3..6 号是四条无为。
// effectDes 274 + effectIcon 2260 指定执行者及时点。其它参数不属于无为。
// https://wiki.biligame.com/seer/精灵:4661
EffectResult wuwei_priority(BattleContext* c,const EffectArgs& a) {
    c->ws.preemptive_level[a.int_args[0]]-=2;
    return ok;
}


EffectResult wuwei_end(BattleContext* ctx,const EffectArgs& a) {
    const int s=a.int_args[0],t=1-s;
    auto& self=ctx->getPet(s);
    if(self.hp<=0 || self.soulMark.id!=2260 || executed_skill_this_round(ctx,s)) return ok;
    for(auto& skill:self.skills){
        if(skill.pp<=0) continue;
        for(const auto& effect:skill.rawEffectRecords){
            if(effect.effect_id!=2190) continue;
            EFFECT_ARG_GUARD(effect.args.size()==1,2190,a,"无为参数");
            switch(effect.args.front()){
            case 3:
                if(!ctx->has_any_active_abnormal_status(s)) continue;
                skill.pp=0;
                ctx->rule_center_.grant_switch_lock(s,2190,t,1,ctx->roundCount+1,
                    EffectScope::ON_STAGE,ctx->round_effect_valid_id[t]);
                break;
            case 4:
                if(executed_skill_this_round(ctx,t)) continue;
                skill.pp=0;
                g_core->pp_reduce(ctx,t,2);
                break;
            case 5:
                if(std::ranges::none_of(ctx->ability_levels[t],[](int lv){return lv>0;})) continue;
                skill.pp=0;
                g_core->break_round_effects(ctx,t);
                break;
            case 6:
                if(self.hp>=max_hp_of(ctx,s)) continue;
                skill.pp=0;
                register_next_rounds_effect(ctx,State::BATTLE_FIRST_MOVE_RIGHT,t,2190,1,
                                            {t,s},wuwei_priority);
                break;
            }
        }
    }
    return ok;
}

// effectInfo.param_type[26]，本次登场所携带的被动。只在相应魂印存在时调整魂印。
bool attribute_sealed(BattleContext* c) {
    for (int i:{0,1})
        if (c->rule_center_.has_seal_kind(i,SealKind::SEAL_ATTRIBUTE,c->roundCount) ||
            c->rule_center_.is_skill_ban(i,c->roundCount)) return true;
    return false;
}

void install_2190_conversion(BattleContext* c, int s) {
    std::array<bool,13> has{};
    for(const auto& skill:c->getPet(s).skills)
        for(const auto& r:skill.rawEffectRecords)
            if(r.effect_id==2190 && r.args.size()==1 && unsigned(r.args[0])<has.size())
                has[r.args[0]]=true;
    const auto mark=c->getPet(s).soulMark.id;
    if(mark==2254 && (has[1] || has[2])) {
        const int delta=50*(int(has[1])-int(has[2]));
        c->event_center_.register_watcher(EventType::EVENT_SKILL_USED,s,c->roundCount,0,false,
            [s,delta](BattleContext* b,const BattleEvent& e) {
                if(e.used_attribute || e.actor<0 || e.actor>1) return;
                const auto& skills=b->getPet(e.actor).skills;
                if(!std::ranges::any_of(skills,[&](const auto& m){return m.id==e.skill_id && m.must_hit;})) return;
                const bool fire=e.actor==s;
                if((fire?b->getPet(s).shield_bank_.total():b->getPet(s).hood_bank_.total())<=0) return;
                int chance=50+(fire?delta:-delta);
                if(chance<=0 || (chance<100 && !roll_skill_percent(*b,2190,2,s,1-s,chance))) return;
                g_core->apply_anomaly_checked(b,1-s,int(fire?AbnormalStatusId::Incinerate:AbnormalStatusId::Icebound),
                    random_anomaly_duration(),s,100,ChanceSource::SoulMark);
                if(fire) b->ws.damage_add_pct[s]+=50;
                else b->ws.damage_reduce_add[s][0]+=50;
            },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2190,BattleCallbackCopy::Audited);
    }
    if(has[7]) {
        c->anomaly_conversion[s][int(AbnormalStatusId::Fear)]=int(AbnormalStatusId::Distraction);
        c->register_pink_damage_effect(PinkDamagePhase::PINK_TO_TRUE_IMMUNE,s,[](BattleContext* b,int owner){
            auto& r=b->resolvedPink;
            if(r.actor==owner && r.target!=owner && attribute_sealed(b)) {
                r.true_damage=r.raw;
                r.final=0;
            }
        },EffectScope::ON_STAGE,BattleCallbackCopy::Audited);
    }
    if(has[8]) {
        c->anomaly_conversion[s][int(AbnormalStatusId::Curse)]=int(AbnormalStatusId::DeathCurse);
        c->register_pink_damage_effect(PinkDamagePhase::IMMUNE,s,[](BattleContext* b,int owner){
            auto& r=b->resolvedPink;
            if(r.target==owner && attribute_sealed(b)) r.final=0;
        },EffectScope::ON_STAGE,BattleCallbackCopy::Audited);
    }
    if(has[9] && mark==1125) {
        c->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),0,0,1125,
                          false,EffectScope::ON_STAGE,0,1125);
        c->rule_center_.grant_reflect(s,c->on_stage[s],1125,s,0);
    }
    if(has[10])
        c->event_center_.register_watcher(EventType::EVENT_DAMAGE_IMMUNED,s,c->roundCount,0,false,
            [s](BattleContext* b,const BattleEvent& e){
                if(e.target!=s || e.damage_kind!=int(DamageKind::NORMAL)) return;
                g_core->heal_amount(b,s,e.amount);
                g_core->dispel_active_anomalies(b,s);
            },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2190,BattleCallbackCopy::Audited);
    if(has[12] && mark==1594)
        c->register_damage_effect(DamagePhase::BLOCK,s,DamageEffectCategory::BLOCK,
            [](BattleContext* b,int owner){
                auto& d=b->resolvedDamage;
                if(d.defenderId!=owner || !d.isRed || !d.isCrit || d.final<=0 || d.skip_routine_block ||
                   b->ws.attack_credential[d.attackerId].ignore_attack_immunity) return;
                // 1594 暴击时 50+50% 免攻，反弹比例 50-50%。
                BattleEvent ev{EventType::EVENT_DAMAGE_IMMUNED,d.attackerId,owner,d.final};
                ev.damage_kind=int(DamageKind::NORMAL);
                b->event_center_.emit(ev);
                d.base=d.afterAdd=d.afterMul=d.final=d.addPct=0;
                d.mulCoef=0;
            },EffectScope::ON_STAGE,BattleCallbackCopy::Audited);
}

void arm_wuwei(BattleContext* c,int s,int,int id) {
    if(!c->plugin_storage.emplace(2190000+s,true).second) return;
    add01_tree::install(c,s);
    install_2190_conversion(c,s);
    c->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.actor!=s) return;
            install_2190_conversion(b,s);
        }, WatcherScope::TEAM);
    constexpr auto st=State::BATTLE_ROUND_END;
    Effect effect(id,0,s,-1,EffectArgs(std::vector<int>{s}),wuwei_end);
    auto ce=std::make_unique<ContinuousEffect>(effect,st,s,-1,c->roundCount);
    ce->source_id_=id;
    ce->scope_=EffectScope::TEAM;
    c->register_skill_effect(st,s,std::move(ce));
}
CARRY_EFFECT(2190,arm_wuwei)
STATE_DISPLAY(2190000,"无为结算（方0）","bool")
STATE_DISPLAY(2190001,"无为结算（方1）","bool")
STATE_DISPLAY(18020002,"受击记录（方0）","bool")
STATE_DISPLAY(18020003,"受击记录（方1）","bool")
STATE_DISPLAY(48610400,"虚之彩结算（方0）","bool")
STATE_DISPLAY(48610401,"虚之彩结算（方1）","bool")
SKILL_EFFECT(529,swap_ratio)
SKILL_EFFECT(1784,guard_window)
SKILL_EFFECT(1800,flower)
CARRY_EFFECT(1802,watch_damage)
SKILL_EFFECT(1802,last_cap)
EffectResult priority_2025(BattleContext* c,const EffectArgs& a) { return priority<2025>(c,a); }
SKILL_EFFECT(2025,priority_2025)
SKILL_EFFECT(2026,own_status)
EffectResult priority_2192(BattleContext* c,const EffectArgs& a) { return priority<2192>(c,a); }
SKILL_EFFECT(2192,priority_2192)
EffectResult priority_2302(BattleContext* c,const EffectArgs& a) { return priority<2302>(c,a); }
SKILL_EFFECT(2302,priority_2302)
EffectResult priority_2349(BattleContext* c,const EffectArgs& a) { return priority<2349>(c,a); }
SKILL_EFFECT(2349,priority_2349)
SKILL_EFFECT(2391,dye)
CARRY_EFFECT(2392,arm_summon)
SKILL_EFFECT(2392,summon)
} // namespace

namespace { constexpr int kCharges1784 = counted_damage::key(1784); }
STATE_DISPLAY_FN(kCharges1784, "非致命攻击免伤剩余次数", counted_damage::display)

namespace { constexpr int kCharges1800 = counted_damage::key(1800); }
STATE_DISPLAY_FN(kCharges1800, "芳缀山河减伤剩余次数", counted_damage::display)
