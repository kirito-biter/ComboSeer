// 2173 按2165转移剩余时长，2304 仅监听当次选择。11703。
#include "limited_skill.h"
#include "../add17_common.h"
#include "../add17_hope.h"
namespace {
EffectResult transferDream(BattleContext *c, const EffectArgs &a) {
    int s = a.int_args[0], t = 1 - s;
    std::vector<std::pair<int, int>> states;
    for (int id : anomaly_pool_all())
        if (g_core->has_active_anomaly(c, t, id)) {
            int r = g_core->get_abnormal_status_end_round(c, t, id) - c->roundCount;
            if (r > 0)
                states.emplace_back(id, r);
        }
    int count = 0;
    for (auto [id, r] : states)
        if (g_core->cure_anomalies(c, t, &id, 1) &&
            a17::landed(g_core->apply_anomaly_raw(c, s, id, r, s)))
            count += a.int_args[2];
    std::vector<int> slots;
    for (int i = 0; i < 5; ++i)
        if (c->getPet(t).skills[i].pp > 0)
            slots.push_back(i);
    for (int i = 0; i < count && !slots.empty(); ++i) {
        int k = choose_skill_range(*c, 2173, i, s, t, 0, int(slots.size()) - 1);
        g_core->pp_zero_slot(c, t, slots[k], s);
        slots.erase(slots.begin() + k);
    }
    return a17::ok;
}
EffectResult invalidDream(BattleContext *c, const EffectArgs &a) {
    int s = a.int_args[0];
    limited_skill::watch(
        c, s, 2304, EventType::EVENT_SKILL_INVALID, WatcherScope::ON_STAGE, 1,
        [s](BattleContext *b, const BattleEvent &e) {
            if (e.actor != s)
                return false;
            g_core->break_round_effects(b, 1 - s);
            int n = hope17::dangerOf(b->getPet(s));
            auto pool = anomaly_pool_control();
            for (int i = 0; i < n && !pool.empty(); ++i) {
                int k = choose_skill_range(*b, 2304, i, s, 1 - s, 0, int(pool.size()) - 1);
                if (!a17::status(b, s, pool[k], ChanceSource::Skill)) {
                    b->grant_skill_invalid(s, 1 - s, -1, 2304, SealKind::SEAL_ATTRIBUTE, 0, 1, false,
                                           EffectScope::ON_STAGE,
                                           b->is_second_mover(s) ? EffectWindowKind::NextRounds
                                                                 : EffectWindowKind::InRounds);
                    hope17::entry(b, s);
                }
                pool.erase(pool.begin() + k);
            }
            return true;
        });
    return a17::ok;
}
} // namespace
SKILL_EFFECT(2173, transferDream)
SKILL_EFFECT(2304, invalidDream)
