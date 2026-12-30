// https://wiki.biligame.com/seer/精灵:3432
// effect_icon 2555，局面依据见 docs/add-06.md
#include "common.h"
#include "add06_helpers.h"
STATE_DISPLAY(2555740, "一方没夜之月剩余回合", "int")
STATE_DISPLAY(2555741, "二方没夜之月剩余回合", "int")
namespace {
using namespace add06;
#include "../add06_moon.h"
struct Mirror {
    int progress = 0;
    int incoming_base = 0;
    bool high = false;
    int attempt_round = -1;
    std::vector<int> incoming;
    // 同轮先于先手判定的附加（如希拓烧伤）也要保留，双方顺序均适用。
    void begin_round(int round) {
        if (round == attempt_round) return;
        attempt_round = round;
        incoming.clear();
    }
};
Mirror &mirrors(C *c, int s) {
    return data<Mirror>(c, s, 255500, true); // 190936_05 T13/17：累计量随镜保留。
}
void count(C *c, int s, int amount) {
    auto &total = mirrors(c, s).progress;
    total += amount;
    if (total >= 500) {
        c->getPet(s).soulmark_storage[2555] = std::min(4, moon06::mirrors(c, s) + total / 500);
        total %= 500;
    }
}
int proportional(int damage, int hp) {
    if (hp <= 0)
        return 0;
    return int(1LL * damage * std::min(50LL, 100LL * damage / hp) / 100);
}
R entry(C *c, A a) {
    int s = resolve_owner_from_args(c, a);
    // 柯尔霍德篇 S1、3432-keerhuode.mjs:270–284。点数减伤后取样，
    // 再与套装等百分比减伤一起结算。蓄镜只记自身这一项。
    c->register_damage_effect(DamagePhase::REDUCE_FLAT, s, DamageEffectCategory::MITIGATE,
                              [](C *w, int side) {
                                  const auto &d = w->resolvedDamage;
                                  if (d.defenderId == side && d.isRed)
                                      mirrors(w, side).incoming_base = d.final;
                              });
    c->register_damage_effect(DamagePhase::REDUCE_PCT, s, DamageEffectCategory::MITIGATE,
                              [](C *w, int side) {
                                  auto &d = w->resolvedDamage;
                                  if (d.defenderId != side || !d.isRed)
                                      return;
                                  const int before = mirrors(w, side).incoming_base, hp = w->getPet(side).hp;
                                  if (hp <= 0 || before <= 0)
                                      return;
                                  d.reduce_extra(int(std::min(50LL, 100LL * before / hp)));
                                  count(w, side, proportional(before, hp));
                              });
    watch(c, s, EventType::EVENT_TAKE_DAMAGE, [s](C *w, const BattleEvent &e) {
        if (e.actor != s || e.target != 1 - s || e.damage_kind != int(DamageKind::NORMAL))
            return;
        int hp = w->getPet(s).hp;
        // 总账 3432 S2：“额外增加”不经过封回血和减疗，也不派发回血事件。
        if (hp <= 0) return;
        w->getPet(s).hp = std::min(hpmax(w, s), hp + proportional(e.amount, hp));
        count(w, s, w->getPet(s).hp - hp);
    });
    for (auto type : {EventType::EVENT_ANOMALY_APPLIED, EventType::EVENT_ANOMALY_IMMUNED,
                      EventType::EVENT_ANOMALY_RESISTED})
        watch(c, s, type, [s](C *w, const BattleEvent &e) {
            if (e.actor == 1 - s && e.target == s && is_valid_abnormal_status_id(e.amount)) {
                auto& m = mirrors(w, s);
                m.begin_round(w->roundCount);
                m.incoming.push_back(e.amount);
            }
        });
    return ok;
}
R start(C *c, A a) {
    int s = resolve_owner_from_args(c, a);
    auto &m = mirrors(c, s);
    m.begin_round(c->roundCount);
    m.high = c->getPet(s).hp * 2 > hpmax(c, s);
    if (c->getPet(s).hp * 2 < hpmax(c, s)) {
        ++c->ws.preemptive_level[s];
        c->ws.damage_add_pct[s] += 100;
    }
    int n = moon06::mirrors(c, s);
    if (n)
        for (int i = 0; i < 6; ++i)
            if (c->ability_level(s, i) < c->ability_level(1 - s, i))
                c->ws.view_levels[s][i] = std::max(n, c->ability_level(1 - s, i));
    return ok;
}
R transfer(C *c, A a) {
    int s = resolve_owner_from_args(c, a), t = 1 - s;
    std::vector<int> list;
    for (int i = 0; i < kOfficialAbnormalStatusSlotCount; ++i)
        if (is_subsidiary_abnormal_status(static_cast<AbnormalStatusId>(i)) &&
            g_core->has_active_anomaly(c, t, i))
            list.push_back(i);
    int n = moon06::mirrors(c, s);
    for (int i = 0; i < n && !list.empty(); ++i) {
        int index = choose_soul_range(*c, 2555, i, s, t, 0, int(list.size()) - 1);
        int id = list[index], duration = c->abnormal_status_end_round[t][id] - c->roundCount;
        list.erase(list.begin() + index);
        if (duration <= 0)
            continue;
        g_core->apply_anomaly(c, s, id, duration, s);
        if (g_core->has_active_anomaly(c, s, id) && g_core->cure_anomalies(c, t, &id, 1)) {
            g_core->heal_amount(c, s, hpmax(c, s) * 3 / 10);
            g_core->pp_restore(c, s, 1, false);
        }
    }
    // S4：镜只决定转移数量。剩余附属直接解除，不为解除部分发治疗或 PP。
    if (!list.empty())
        g_core->cure_anomalies(c, t, list.data(), int(list.size()));
    return ok;
}
R end(C *c, A a) {
    int s = resolve_owner_from_args(c, a), t = 1 - s;
    if (!mirrors(c, s).high)
        return ok;
    auto attempts = mirrors(c, s).incoming;
    for (int id : attempts)
        g_core->apply_anomaly(c, t, id, random_anomaly_duration(), s);
    int delta = 0;
    for (int i = 0; i < kOfficialAbnormalStatusSlotCount; ++i)
        delta += int(g_core->has_active_anomaly(c, s, i)) - int(g_core->has_active_anomaly(c, t, i));
    if (delta)
        moon06::give(c, t, 2 * g_core->dispel_active_anomalies(c, s));
    return ok;
}
} // namespace
SOUL_PROGRAM(
    2555,
    {SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, &entry, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_FIRST_MOVE_RIGHT, &start, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_ROUND_END, &transfer, false, false, SoulScope::STAGE, true),
     SoulMarkNodeRef(State::BATTLE_ROUND_REDUCTION_NEW_ROUND_END, &end, false, false, SoulScope::STAGE,
                     true)});
