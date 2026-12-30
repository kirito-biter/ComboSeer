// effect_icon 2427 神谕版；按实际存活数和实际使用历史计数。见 docs/add-02.md
#include "add02_souls.h"
#include "../add02_ancient.h"
namespace {
using namespace a02;
using namespace ancient;
R on_replacement(C *c, A a) {
    const int t = a.int_args[0], slot = c->prev_on_stage_slot[t];
    if (slot < 0 || slot >= 6) return ok;
    auto &old = c->seerRobot[t].elfPets[slot];
    const int n = layers(old);
    if (!n) return ok;
    remove_mark(old.marks, aweId);
    const int amount = std::max(90, resolve_pet_max_hp(c->getPet(t)) * 9 / 100);
    g_core->deal_pink_damage(c, t, n * amount, DamageKind::FIXED, 1 - t);
    return ok;
}
R enter(C *c, A a) {
    if (!onstage_has_soul_mark(c, resolve_owner_from_args(c, a), 2427)) return R::kOk;
    int s = owner(c, a);
    auto &p = c->getPet(s);
    auto &m = p.on_stage_storage;
    //
    // 六只存活时仍见 4464[10]/[20]，魂帝产生的骸计入阵亡，消逝的不算。
    const int alive = c->seerRobot[s].allive();
    const int dead = g_core->count_dead(c, s, DeadScope::ALL);
    p.shield_bank_.add(ShieldBank::kSoulShieldPriority, 100 * alive, 2427, 0);
    m[Crit] = alive / 2;
    m[Block] = alive / 3;
    m[Half] = dead / 2;
    m[Extra] = dead / 3;
    m[Boost] = dead * 10;
    m[End] = ((alive > 0) + (alive >= 2) + (alive >= 3) + (dead > 0) + (dead >= 2) + (dead >= 3)) / 2;
    // effect_des 468、乔列尼德(觉) S3-2。持印者换下时，先结算接替者的固伤，
    // 再激活接替者魂印（包括武心婵首登红鳞）。施放者换下不解除已施加的印记。
    if (p.soulmark_storage.try_emplace(Awe, true).second) {
        const int t = 1 - s;
        const auto stage = State::OPERATION_ENTER_EXIT_STAGE;
        Effect damage(aweId, 0, t, -1, EffectArgs(std::vector<int>{t}), on_replacement);
        auto node = std::make_unique<ContinuousEffect>(damage, stage, t, -1, c->roundCount);
        node->scope_ = EffectScope::TEAM;
        node->source_id_ = 2427;
        c->passive_effects.register_effect(stage, t, std::move(node), c->round_effect_valid_id[t]);
    }
    watch(c, s, 2427, EventType::EVENT_ANOMALY_APPLIED, [s](C *b, const BattleEvent &e) {
        if (e.target != s ||
            abnormal_derivation(AbnormalStatusId(e.amount)).group == AbnormalDerivationGroup::None)
            return;
        auto &n = b->getPet(s).on_stage_storage[End];
        if (any_int_or(n) > 0) {
            n = any_int_or(n) - 1;
            g_core->set_abnormal_status_end_round(b, s, e.amount, b->roundCount);
        }
    });
    watch(c, s, 2427, EventType::EVENT_SKILL_USED, [s](C *b, const BattleEvent &e) {
        auto &x = b->getPet(s);
        auto &m = x.on_stage_storage;
        if (e.actor != s) {
            if (any_int_or(m[Waiting])) {
                will(x);
                m[Waiting] = 0;
            }
            return;
        }
        auto *k = choice(b, s);
        if (!k) return;
        x.on_stage_storage[Last] = int(k->type);
    });
    //
    watch(c, s, 2427, EventType::EVENT_HIT, [s](C *b, const BattleEvent &e) {
        if (e.actor != 1 - s) return;
        auto &m = b->getPet(s).on_stage_storage;
        if (any_int_or(m[Half]) > 0 && any_int_or(m[HalfRound], -1) != b->roundCount) {
            m[Half] = any_int_or(m[Half]) - 1;
            m[HalfRound] = b->roundCount;
        }
    });
    c->register_damage_effect(DamagePhase::GUARD_DETECT, s, DamageEffectCategory::MITIGATE, [s](C *b, int) {
        auto &d = b->resolvedDamage;
        if (d.defenderId != s || !d.isRed) return;
        auto &m = b->getPet(s).on_stage_storage;
        if (any_int_or(m[HalfRound], -1) == b->roundCount) d.final /= 2;
    });
    c->register_damage_effect(DamagePhase::BLOCK, s, DamageEffectCategory::BLOCK, [s](C *b, int) {
        auto &d = b->resolvedDamage;
        auto &v = b->getPet(s).on_stage_storage[Block];
        if (d.defenderId == s && d.isCrit && any_int_or(v) > 0) {
            v = any_int_or(v) - 1;
            g_core->break_round_effects(b, s);
            d.final = 0;
        }
    });
    c->register_pink_damage_effect(PinkDamagePhase::REDUCE_EXTRA, s, [s](C *b, int) {
        if (b->resolvedPink.target == s &&
            any_int_or(b->getPet(s).on_stage_storage[HalfRound], -1) == b->roundCount)
            b->resolvedPink.final /= 2;
    });
    watch(c, s, 2427, EventType::EVENT_TAKE_DAMAGE, [s](C *b, const BattleEvent &e) {
        if (e.damage_kind == int(DamageKind::FIXED)) {
            auto &v = b->getPet(s).soulmark_storage[Fixed];
            v = any_int_or(v) + e.amount;
        }
    });
    return ok;
}
R start(C *c, A a) {
    if (!onstage_has_soul_mark(c, resolve_owner_from_args(c, a), 2427)) return R::kOk;
    int s = owner(c, a);
    auto &p = c->getPet(s);
    auto &m = p.on_stage_storage;
    auto &v = p.soulmark_storage;
    v[Previous] = any_int_or(v[Fixed]);
    v[Fixed] = 0;
    m[Heal] = 0;
    m[Waiting] = 0;
    m[New] = 0;
    auto *k = choice(c, s);
    if (!k) return ok;
    // 145309_02 T4–5：上次技能按本次在场记录。逆命之威仍随本体。
    if (!m.count(Last)) {
        m[Waiting] = 1;
        m[New] = 1;
        return ok;
    }
    if (any_int_or(m[Last]) == int(k->type)) {
        g_core->pp_restore(c, s, 1, false);
        ++c->ws.preemptive_level[s];
    } else {
        int old = p.hp;
        g_core->heal_amount(c, s, p.numericalBase.arr[5] / 3);
        m[Heal] = p.hp - old;
    }
    return ok;
}
R view(C *c, A a) {
    if (!onstage_has_soul_mark(c, resolve_owner_from_args(c, a), 2427)) return R::kOk;
    int s = owner(c, a);
    auto &p = c->getPet(s);
    if (auto *k = choice(c, s);
        k && k->type != SkillType::Attribute && any_int_or(p.on_stage_storage[Crit]) > 0)
        c->ws.must_crit[s] = true;
    int n = any_int_or(p.soulmark_storage[Will]);
    if (n)
        for (auto &l : c->ws.view_levels[s])
            if (l < 0) l = std::max(n, -l);
    c->ws.damage_add_pct[s] += any_int_or(p.on_stage_storage[Boost]);
    return ok;
}
//
// 所以在实际出招侧的命中前节点消费，跳过空过、道具和控制导致的未出招。
R break_before_hit(C *c, A a) {
    int s = owner(c, a);
    auto *k = choice(c, s);
    if (!k || k->type == SkillType::Attribute || !onstage_has_soul_mark(c, s, 2427)) return ok;
    auto &left = c->getPet(s).on_stage_storage[Crit];
    if (int n = any_int_or(left); n > 0) {
        left = n - 1;
        g_core->break_round_effects(c, 1 - s);
    }
    return ok;
}
R acted(C *c, A a) {
    if (!onstage_has_soul_mark(c, resolve_owner_from_args(c, a), 2427)) return R::kOk;
    int s = owner(c, a);
    auto &m = c->getPet(s).on_stage_storage;
    if (!c->ws.skill_used[s]) return ok;
    if (!any_int_or(m[New])) awe(c, s, 1);
    if (int n = any_int_or(m[Heal])) {
        m[Heal] = 0;
        g_core->deal_pink_damage(c, 1 - s, n, DamageKind::PERCENT_VALUE, s);
    }
    return ok;
}
SOUL_PROGRAM(2427,
             {SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, enter, false, false, SoulScope::STAGE, true),
              SoulMarkNodeRef(State::BATTLE_ROUND_START, start, false, false, SoulScope::STAGE, true),
              SoulMarkNodeRef(State::BATTLE_FIRST_MOVE_RIGHT, view, false, false, SoulScope::STAGE, true),
              SoulMarkNodeRef(State::BATTLE_FIRST_BEFORE_SKILL_HIT, break_before_hit, false, false, SoulScope::STAGE, true),
              SoulMarkNodeRef(State::BATTLE_SECOND_BEFORE_SKILL_HIT, break_before_hit, false, false, SoulScope::STAGE, true),
              SoulMarkNodeRef(State::BATTLE_FIRST_AFTER_ACTION, acted, false, false, SoulScope::STAGE, true),
              SoulMarkNodeRef(State::BATTLE_SECOND_AFTER_ACTION, acted, false, false, SoulScope::STAGE,
                              true)})
} // namespace
