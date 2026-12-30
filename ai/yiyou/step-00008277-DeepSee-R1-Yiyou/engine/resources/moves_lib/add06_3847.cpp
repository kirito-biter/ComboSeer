// https://wiki.biligame.com/seer/精灵:3847
// effect_info / moves 参数，实战依据见 docs/add-06.md
#include "common.h"
#include <primitives/battle_primitives.h>
namespace {
EffectResult priority(BattleContext *c, const EffectArgs &a) {
    int s = a.int_args[0];
    if (is_predator(c, 1 - s))
        ++c->ws.preemptive_level[s];
    return EffectResult::kOk;
}
EffectResult reverse_trip(BattleContext *c, const EffectArgs &a) {
    auto p = a.int_args;
    if (!g_core
             ->attach_random_anomalies(c, p[1], anomaly_pool_all(), p[2], 100, p[0], ChanceSource::Skill)
             .landed)
        register_next_rounds_effect(c, State::BATTLE_FIRST_MOVE_RIGHT, p[0], 1078, p[3],
                                    {p[0], p[1], p[4]}, [](BattleContext *w, const EffectArgs &b) {
                                        int s = b.int_args[0];
                                        if (w->roundChoice[s][0] == 1 && !selected_skill_is_attack(w, s))
                                            w->ws.preemptive_level[s] += b.int_args[2];
                                        return EffectResult::kOk;
                                    });
    return EffectResult::kOk;
}
struct Pact {
    int type, remaining, damage;
};
using Pacts = std::vector<Pact>;
Pacts &pacts(BattleContext *c, int s) {
    auto &v = c->getPet(s).on_stage_storage[2284];
    if (!v.has_value())
        v = Pacts{};
    return std::any_cast<Pacts &>(v);
}
EffectResult strip(BattleContext *c, const EffectArgs &a) {
    int s = a.int_args[0], t = 1 - s;
    auto &store = c->getPet(s).soulmark_storage;
    bool corpse = false;
    for (auto &x : c->extra_spirits[s])
        corpse |= x.source_effect_id == 2526 && x.state == ExtraSpiritState::DEAD;
    std::vector<int> types;
    for (int i = 0; i < 2; ++i) {
        int el = c->ws.view_elementalAttributes[t][i];
        if (el > 0 && el != 8 && std::find(types.begin(), types.end(), el) == types.end())
            types.push_back(el);
    }
    if (types.empty())
        return EffectResult::kOk;
    for (int i = 0; i < 2; ++i)
        c->elf_element_view[t][i] = c->ws.view_elementalAttributes[t][i] = i ? 0 : 8;
    if (corpse)
        store[2284] = any_int_or(store[2284]) + 50 * int(types.size());
    auto result = g_core->attach_random_anomalies(c, t, anomaly_pool_control(), int(types.size()), 100,
                                                  s, ChanceSource::Skill);
    for (int i = result.landed; i < int(types.size()); ++i)
        pacts(c, s).push_back({types[i], a.int_args[2], a.int_args[3]});
    if (pacts(c, s).empty())
        return EffectResult::kOk;
    if (c->getPet(s).on_stage_storage.count(228401))
        return EffectResult::kOk;
    c->getPet(s).on_stage_storage[228401] = true;
    // 魂帝篇“系别剥离与咒骸魂契”：本次行动结束就能打第一段。
    // 额外行动的被动桶也覆盖被控跳过出手的路径，道具和切换不耗次数。
    for (auto st : {State::BATTLE_FIRST_EXTRA_ACTION, State::BATTLE_SECOND_EXTRA_ACTION}) {
        Effect e(2284, 0, s, -1, EffectArgs(std::vector<int>{s, t}),
                 [](BattleContext *w, const EffectArgs &b) {
                     int side = b.int_args[0];
                     auto &v = pacts(w, side);
                     if (v.empty() || w->roundChoice[side][0] != 1 ||
                         w->getPet(side).hp <= 0 || w->getPet(1-side).hp <= 0)
                         return EffectResult::kOk;
                     // 每个失败的系别各给两次。按剥离顺序轮转，每次行动只消费一段。
                     auto x = v.front();
                     v.erase(v.begin());
                     if (--x.remaining > 0) v.push_back(x);
                     int elem[2] = {x.type, 0};
                     g_core->deal_attribute_damage(
                         w, 1 - side, x.damage + any_int_or(w->getPet(side).soulmark_storage[2284]),
                         elem, side);
                     return EffectResult::kOk;
                 });
        auto node = std::make_unique<ContinuousEffect>(e, st, s, -1, c->roundCount);
        node->scope_ = EffectScope::ON_STAGE;
        node->source_id_ = 2284;
        c->passive_effects.register_effect(st, s, std::move(node), c->round_effect_valid_id[s]);
    }
    return EffectResult::kOk;
}
// CARRY 在战前扫描背包，后备也有一具。登记在本体槽，登场不重复发放。
void summon(BattleContext *c, int side, int index, int id) {
    for (int slot = 0; slot < 6; ++slot) {
        auto &pet = c->seerRobot[side].elfPets[slot];
        if (pet.skills[index].id != 38455 || pet.soulmark_storage.count(id))
            continue;
        c->extra_spirits[side].push_back({19, ExtraSpiritState::DEAD, id, side, slot});
        pet.soulmark_storage[id] = true;
    }
}
} // namespace
SKILL_EFFECT(1078, reverse_trip);
SKILL_EFFECT(2058, priority);
SKILL_EFFECT(2284, strip);
CARRY_EFFECT(2526, summon);
