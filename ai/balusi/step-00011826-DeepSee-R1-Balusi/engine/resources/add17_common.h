#pragma once
namespace a17 {
constexpr auto ok = EffectResult::kOk;
inline bool landed(ApplyAnomalyResult r) {
    return r == ApplyAnomalyResult::SUCCESS || r == ApplyAnomalyResult::DURATION_EXTENDED ||
           r == ApplyAnomalyResult::REPLACED_EXISTING || r == ApplyAnomalyResult::CONVERTED;
}
inline bool status(BattleContext *c, int s, int id, ChanceSource src, int pct = 100) {
    return landed(g_core->apply_anomaly_checked(c, 1 - s, id, random_anomaly_duration(), s, pct, src));
}
inline bool up(BattleContext *c, int s) {
    for (int i = 0; i < 6; ++i)
        if (c->ability_levels[s][i] > 0)
            return true;
    return false;
}
inline int signs(ElfPet &p) { return any_int_or(p.soulmark_storage[213800]); }
inline void add(ElfPet &p, int n) { p.soulmark_storage[213800] = std::min(4, signs(p) + n); }
inline void immune(BattleContext *c, int s, int n, int id, EffectScope scope) {
    c->grant_immunity(s, ImmunityType::ANOMALY, coverage_all(), 0, 0, 0, false, scope, n, id);
}
} // namespace a17
