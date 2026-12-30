#pragma once

#include <fsm/battleContext.h>
#include <utils/sbs_rand.h>
#include <cstdint>

namespace sbs {
// ── 状态签名：逐决策点记一条，确定性双跑逐条比对 ─────────────────────────
inline std::uint64_t fnv1a(std::uint64_t h, std::uint64_t v) {
    h ^= v;
    h *= 1099511628211ULL;
    return h;
}

inline std::uint64_t battle_signature(const BattleContext& ctx, const SbsRng& driver_rng) {
    std::uint64_t h = 1469598103934665603ULL;
    h = fnv1a(h, ctx.rng().state());
    h = fnv1a(h, driver_rng.state());
    h = fnv1a(h, static_cast<std::uint64_t>(ctx.roundCount));
    h = fnv1a(h, static_cast<std::uint64_t>(ctx.currentState));
    h = fnv1a(h, static_cast<std::uint64_t>(ctx.current_player_id_));
    for (int side = 0; side < 2; ++side) {
        h = fnv1a(h, static_cast<std::uint64_t>(ctx.on_stage[side]));
        h = fnv1a(h, static_cast<std::uint64_t>(ctx.seerRobot[side].allive()));
        for (const auto& [item_id, count] : ctx.seerRobot[side].medicines) {
            h = fnv1a(h, static_cast<std::uint64_t>(item_id));
            h = fnv1a(h, static_cast<std::uint64_t>(count));
        }
        for (int slot = 0; slot < 6; ++slot) {
            const ElfPet& pet = ctx.seerRobot[side].elfPets[slot];
            h = fnv1a(h, static_cast<std::uint64_t>(pet.id));
            h = fnv1a(h, static_cast<std::uint64_t>(pet.hp));
            h = fnv1a(h, static_cast<std::uint64_t>(pet.numericalBase[NumericalPropertyIndex::HP]));
            for (int s = 0; s < 5; ++s) {
                h = fnv1a(h, static_cast<std::uint64_t>(pet.skills[s].id));
                h = fnv1a(h, static_cast<std::uint64_t>(pet.skills[s].pp));
            }
            for (int lv = 0; lv < 6; ++lv) {
                h = fnv1a(h, static_cast<std::uint64_t>(ctx.ability_levels[side][lv]));
            }
        }
    }
    return h;
}

}  // namespace sbs
