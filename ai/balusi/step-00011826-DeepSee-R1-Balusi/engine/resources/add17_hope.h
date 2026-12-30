#pragma once
// effect_des 289–291。花可毁，危机感在全场保留。共享 int 槽避免插件间私有 any 类型。
namespace hope17 {
constexpr int danger = 238692, entryRound = 238693, reflected = 238694, lastBreak = 238695, matured = 238697;
inline int dangerOf(ElfPet &p) { return any_int_or(p.soulmark_storage[danger]); }
inline void entry(BattleContext *c, int s) {
    auto &mem = c->getPet(s).on_stage_storage;
    if (any_int_or(mem[entryRound], -1) == c->roundCount)
        return;
    mem[entryRound] = c->roundCount;
    c->grant_immunity(s, ImmunityType::ANOMALY, coverage_all(), 0, 1, 0, false, EffectScope::ON_STAGE, 0,
                      2386);
    c->rule_center_.grant_reflect(s, -1, 2386, s, 1, EffectScope::ON_STAGE, 0, c->roundCount);
    c->event_center_.register_watcher(
        EventType::EVENT_ANOMALY_IMMUNED, s, c->roundCount, 1, false,
        [s](BattleContext *b, const BattleEvent &e) {
            if (e.target == s)
                b->getPet(s).on_stage_storage[reflected] = b->roundCount;
        },
        WatcherScope::ON_STAGE, c->watcher_valid_id[s], 2386, BattleCallbackCopy::Audited);
}
} // namespace hope17
