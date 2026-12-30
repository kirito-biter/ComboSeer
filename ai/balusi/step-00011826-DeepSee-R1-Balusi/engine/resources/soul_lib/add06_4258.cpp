// https://wiki.biligame.com/seer/精灵:4258
// effect_icon 1845、2545，局面依据见 docs/add-06.md
#include "common.h"
#include <cstdio>
#include "add06_helpers.h"
namespace {
using namespace add06;
// effect_des 138–140、556–559。计数随本体，触发和封印只跟本次在场。
struct Drone {
    int count = 5, wait = 0, next = 0, added = 0;
};
struct Field {
    int mine = -1, hit = -1, slow = -1;
};
Drone &drone(C *c, int s) {
    // 与招式 2545 的形态（int）分离，编号只用于本体的执行者。
    return data<Drone>(c, s, 4258001, true);
}
bool showDrone(const std::any& stored, DecodedValue& out) {
    auto* d = std::any_cast<Drone>(&stored);
    if (!d) return false;
    std::snprintf(out.text, sizeof(out.text), "%d", d->count);
    return true;
}
STATE_DISPLAY_FN(4258001, "执行者数量", showDrone)
Field &field(C *c, int s) {
    return data<Field>(c, s, 1845);
}
bool modern(C *c, int s) {
    return c->getPet(s).soulMark.id == 2545;
}
void adjust(C *c, int s, int n) {
    auto &d = drone(c, s);
    auto &p = c->getPet(s);
    for (int i = 0; i < 5; ++i) {
        auto stat = static_cast<NumericalPropertyIndex>(i);
        p.numericalBase[stat] += 8 * (n - d.added);
        p.numericalProperties[stat] += 8 * (n - d.added);
    }
    //
    // 混战 1124：无为觉者可能已把本体消逝至 0/0。走正式上限接口，
    // 消逝者不再调整，未消逝者上限最低为 1，撤架也不会复活阵亡者。
    const int delta = 8 * (n - d.added);
    const bool initial_full = !d.added && p.hp > 0 && p.hp == hpmax(c, s);
    if (delta < 0) {
        g_core->reduce_max_hp_flat(c, s, c->on_stage[s], -delta, 1);
    } else if (delta > 0) {
        const int cap = g_core->raise_max_hp_flat(c, s, c->on_stage[s], delta);
        if (initial_full && cap > 0) p.hp = cap;
    }
    d.count = d.added = n;
}
bool copy_damage_immunity(C *c, int s, int n) {
    int t = 1 - s;
    if (n > 1 && c->getPet(t).soulMark.id != 2545) {
        // 次数免伤也可能由魂印发出，按来源识别，不能仅按免控层级判断。
        // 先收集再发放，避免迭代过程中扩容。
        std::vector<RuleTicket> copy;
        for (const auto &ticket : c->rule_center_.entries()) {
            if (ticket.category != RuleCategory::IMMUNE || ticket.target != t ||
                ticket.source_owner != t)
                continue;
            if (!ticket.soul && ticket.source_effect_id != c->getPet(t).soulMark.id)
                continue;
            if (ticket.subtype != int(ImmunityType::DAMAGE) &&
                ticket.subtype != int(ImmunityType::PINK_DAMAGE))
                continue;
            if (ticket.register_round > c->roundCount ||
                c->rule_center_.is_expired(ticket, c->roundCount))
                continue;
            // S1-3 只复制本轮生效的免伤，后排登记的带条件免疫未必保护当前对手。
            if (ticket.anomaly_condition && !ticket.anomaly_condition(c, -1)) continue;
            copy.push_back(ticket);
        }
        int index = 0;
        for (const auto &ticket : copy) {
            c->grant_immunity(s, static_cast<ImmunityType>(ticket.subtype), ticket.coverage, 0, 1, 0,
                              true, EffectScope::ON_STAGE, ticket.remaining_counts, 254500 + index++);
            if (modern(c, s)) c->getPet(s).on_stage_storage[254556] = c->roundCount;
        }
        return !copy.empty();
    }
    return false;
}
//
R inherited(C *c, A a) {
    const int s = a.int_args[0], slot = a.int_args[1];
    auto &fallen = c->seerRobot[s].elfPets[slot];
    if (fallen.hp > 0) return ok;
    auto &left = fallen.soulmark_storage[2545001];
    int n = any_int_or(left);
    if (copy_damage_immunity(c, s, n)) left = n - 1;
    return ok;
}
R entry(C *c, A a) {
    int s = resolve_owner_from_args(c, a);
    if (modern(c, s)) {
        adjust(c, s, drone(c, s).count);
        watch(c, s, EventType::EVENT_DEATH, [s](C *w, const BattleEvent &e) {
            if (e.target == s && drone(w, s).count) {
                w->extra_spirits[s].push_back({6, ExtraSpiritState::ALIVE, 2545, s, w->on_stage[s]});
                w->getPet(s).soulmark_storage[2545001] = drone(w, s).count;
                adjust(w, s, 0);
                auto phase = State::BATTLE_FIRST_MOVE_RIGHT;
                Effect effect(2545, 0, s, -1, EffectArgs(std::vector<int>{s, w->on_stage[s]}), inherited);
                auto ce = std::make_unique<ContinuousEffect>(effect, phase, s, -1, w->roundCount + 1);
                ce->scope_ = EffectScope::TEAM;
                ce->source_id_ = 2545;
                w->register_soulmark_effect(phase, s, std::move(ce));
            }
        });
    }
    watch(c, s, EventType::EVENT_HIT, [s](C *w, const BattleEvent &e) {
        if (e.actor == s)
            field(w, s).hit = w->roundCount;
    });
    return ok;
}
R priority(C *c, A a) {
    int s = resolve_owner_from_args(c, a), t = 1 - s;
    if (field(c, s).slow == c->roundCount)
        --c->ws.preemptive_level[t];
    if (!modern(c, s))
        return ok;
    int n = drone(c, s).count;
    // effect_des 556、环·源篇 24、参考 engine.mjs 2031–2057。面板仍显示已加的值。
    for (int& flat : c->ws.flat_after_level[s]) flat = 8 * drone(c, s).added;
    int slot = c->roundChoice[s][1];
    if (n && c->roundChoice[s][0] == 1 && slot >= 0 && slot < 5 &&
        c->getPet(s).skills[slot].type != SkillType::Attribute)
        c->ws.must_hit_grant[s] = true;
    if (c->roundChoice[s][0] == 1 && slot >= 0 && slot < 5) {
        // 总账 SYS-08：第五继承无视提升，选择期即忽略对手正速度级。
        for (const auto& row : c->getPet(s).skills[slot].rawEffectRecords)
            if (row.effect_id == 2566) {
                auto& speed = c->ws.view_levels[t][4];
                speed = std::min(speed, 0);
            }
    }
    copy_damage_immunity(c, s, n);
    return ok;
}
R after(C *c, A a) {
    int s = resolve_owner_from_args(c, a), t = 1 - s;
    if (!used(c, s))
        return ok;
    auto &f = field(c, s);
    bool up = modern(c, s);
    if (!attack(c, s)) {
        if (!up)
            f.mine = c->skill_use_seq[t];
        return ok;
    }
    if (!up && f.hit != c->roundCount)
        return ok;
    int red = c->ws.round_taken_attack_damage[t];
    auto &h = c->last_landed_hit[t][c->on_stage[t]];
    int amount = up ? (h.round == c->roundCount && h.actor == s ? h.round_skill_damage * 40 / 100 : 0)
                    : red * 80 / 100;
    if (up)
        g_core->deal_true_damage(c, t, amount, s);
    else
        g_core->deal_pink_damage(c, t, amount, DamageKind::PERCENT_VALUE, s);
    g_core->heal_amount(c, s, amount * (up ? 2 : 1));
    if (up || red != 300) {
        auto seal = red > 300 ? SealKind::SEAL_ATTACK : SealKind::SEAL_ATTRIBUTE;
        if (up)
            c->grant_skill_invalid(s, t, -1, 2545, seal, 0, 1, false);
        c->grant_skill_invalid(s, t, -1, up ? 557 : 138, seal, 0, 1, false, EffectScope::ON_STAGE,
                               EffectWindowKind::NextRounds);
    }
    return ok;
}
R end(C *c, A a) {
    int s = resolve_owner_from_args(c, a), t = 1 - s;
    auto &f = field(c, s);
    int red = c->ws.round_taken_attack_damage[s];
    if (f.mine >= 0 && c->skill_use_seq[t] > f.mine) {
        f.mine = -1;
        g_core->fixed_damage(c, t, 300);
    }
    if (red > 300)
        f.slow = c->roundCount + 1;
    if (!modern(c, s)) {
        if (red > 0 && red < 300) {
            g_core->pp_reduce(c, t, 1);
            g_core->pp_restore(c, s, 1, false);
        }
        return ok;
    }
    if (attack(c, t) && red <= 300)
        for (int i = 0; i < 5; ++i)
            g_core->pp_restore_points(c, s, i, c->getPet(s).skills[i].maxPP * 40 / 100);
    // 阵亡后仅遗留的执行者生效，不能在死后选择前又给本体补一架。
    if (c->getPet(s).hp <= 0) return ok;
    auto &d = drone(c, s);
    if (d.count > 0 && any_int_or(c->getPet(s).on_stage_storage[254556], -1) == c->roundCount)
        adjust(c, s, d.count - 1);
    // 参考 spirits/4258:225–230。满编没有补架，不消耗首次冷却。
    if (d.count < 5 && (!used(c, s) || !used(c, t)) && c->roundCount >= d.next) {
        adjust(c, s, std::min(5, d.count + 1));
        d.wait = std::min(4, d.wait + 1);
        d.next = c->roundCount + d.wait + 1;
    }
    return ok;
}
} // namespace
SOUL_PROGRAM(
    1845,
    {SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, &entry, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_FIRST_MOVE_RIGHT, &priority, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_FIRST_AFTER_ACTION, &after, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_SECOND_AFTER_ACTION, &after, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_ROUND_REDUCTION_NEW_ROUND_END, &end, false, false, SoulScope::STAGE,
                     true)});
SOUL_PROGRAM(
    2545,
    {SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, &entry, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_FIRST_MOVE_RIGHT, &priority, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_FIRST_AFTER_ACTION, &after, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_SECOND_AFTER_ACTION, &after, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_OLD_ROUND_END_2, &end, false, false, SoulScope::STAGE, true)});
