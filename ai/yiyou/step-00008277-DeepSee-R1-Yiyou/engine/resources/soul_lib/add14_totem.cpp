// 1874，DES 178。图腾随一方存在，庇护可由 1739 同步解放。docs/add-14.md
#include "add14_common.h"
#include "../add14_totem.h"
namespace {
using namespace add14;
STATE_DISPLAY(4288000, "龙械图腾（方0）", "Totem")
STATE_DISPLAY(4288001, "龙械图腾（方1）", "Totem")
R enter(C *c, A a) {
    int s = a.int_args[0];
    auto &v = totem(c, s);
    if (!v.active || (v.until >= 0 && c->roundCount > v.until))
        v = Totem{};
    v.active = true;
    v.until = -1;
    v.entry = c->roundCount;
    watch(c, s, EventType::EVENT_SKILL_USED, [s](C *b, const BattleEvent &e) {
        if (e.actor == s && e.skill_id == 35442)
            totem(b, s).used = true;
    });
    return ok;
}
void protect(C *c, int s) {
    auto mask = totem(c, s).mask;
    if (mask)
        c->grant_immunity(s, ImmunityType::ANOMALY, coverage_all(), mask, 1, 0, true, EffectScope::ON_STAGE,
                          0, 1874, ImmunityTier::Modern,
                          [s](const C *b, int) { return (totem(const_cast<C *>(b), s).blessings & 1) != 0; });
}
R start(C *c, A a) {
    int s = a.int_args[0];
    auto &v = totem(c, s);
    if (!v.active)
        return ok;
    if (c->getPet(s).id != 4288 && v.until < 0)
        v.until = c->roundCount + 1;
    if (v.until >= 0 && c->roundCount > v.until) {
        v = Totem{};
        return ok;
    }
    if (v.blessings & 1)
        protect(c, s);
    if (v.blessings & 2)
        c->getPet(s).hood_bank_.add(ShieldBank::kSoulShieldPriority, 300, 1874, 0);
    if (v.blessings & 4)
        c->getPet(s).shield_bank_.add(ShieldBank::kSoulShieldPriority, 300, 1874, 0);
    if (v.block == c->roundCount)
        c->ws.priority_nullified[1 - s] = true;
    return ok;
}
R priority(C *c, A a) {
    int s = a.int_args[0], t = 1 - s;
    auto &v = totem(c, s);
    if (!v.active)
        return ok;
    if (v.slow == c->roundCount)
        --c->ws.preemptive_level[t];
    if (attack(c, t)) {
        auto &m = c->getPet(t).skills[c->roundChoice[t][1]];
        if (g_core->restraint_multiplier(m.element, c->ws.view_elementalAttributes[s]) > 2)
            c->ws.restraint_view[t] = 2;
    }
    return ok;
}
R end(C *c, A a) {
    int s = a.int_args[0];
    auto &v = totem(c, s);
    if (!v.active)
        return ok;
    if (c->getPet(s).id == 4288) {
        int old = v.blessings;
        if (!(old & 1)) {
            std::vector<int> controls, active;
            for (int i = 0; i <= kOfficialAbnormalStatusMaxId; ++i)
                if (is_control_abnormal_status(AbnormalStatusId(i))) {
                    controls.push_back(i);
                    if (g_core->has_active_anomaly(c, s, i))
                        active.push_back(i);
                }
            if (!active.empty()) {
                v.blessings |= 1;
                g_core->cure_anomalies(c, s, active.data(), int(active.size()));
                for (int i = 0; i < 3; ++i) {
                    int j = choose_soul_range(*c, 1874, i + 1, s, s, 0, int(controls.size()) - 1);
                    v.mask |= 1ULL << controls[j];
                    controls.erase(controls.begin() + j);
                }
                protect(c, s);
            }
        }
        if (!(old & 2))
            for (int i = 0; i < 6; ++i)
                if (c->ability_levels[s][i] < 0) {
                    v.blessings |= 2;
                    v.slow = c->roundCount + 1;
                    break;
                }
        if (!(old & 4))
            for (int i = 0; i < 4; ++i)
                if (c->getPet(s).skills[i].id > 0 && c->getPet(s).skills[i].pp == 0) {
                    v.blessings |= 4;
                    c->rule_center_.grant_switch_lock(s, 1874, 1 - s, 1, c->roundCount + 1);
                    break;
                }
        if (old != v.blessings && v.entry == c->roundCount)
            v.block = c->roundCount + 1;
        if (!v.used)
            g_core->pp_restore(c, s, 1, false);
    }
    if (v.blessings & 1)
        restore_hp14(c, s, 300);
    return ok;
}
#define TEAM14(st, f) SoulMarkNodeRef(State::st, &f, false, false, SoulScope::ROSTER, true)
SOUL_PROGRAM(1874, {ADD14_NODE(OPERATION_ENTER_EXIT_STAGE, enter), TEAM14(BATTLE_ROUND_START, start),
                    TEAM14(BATTLE_FIRST_MOVE_RIGHT, priority), TEAM14(BATTLE_ROUND_END, end)});
} // namespace
