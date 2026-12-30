// 库坦 4503「庖」effect_icon 1717 / 2108。
// Fight Lab《时点一览》通用攻击后早于自然扣费，《术语二》封效果保留红伤。
// https://wiki.biligame.com/seer/精灵:4503
#include "common.h"
#include "../moves_lib/add09_carrier.h"

namespace {
constexpr int mark = 2108;
constexpr auto ok = EffectResult::kOk;

EffectResult seal_next(BattleContext* c, const EffectArgs& a) {
    const int s = a.int_args[0];
    if (c->on_stage[s] != a.int_args[1] || c->getPet(s).hp <= 0) return ok;
    const auto& row = c->getPet(s).soulMark.args.owned_int_args;
    for (bool attr : {false, true}) {
        c->rule_center_.grant_hit_invalid(s, c->on_stage[s], mark, int(HitInvalidMode::kEffectsOnly),
            0, attr, EffectScope::ON_STAGE, c->round_effect_valid_id[s], row.at(4), c->roundCount+1);
    }
    return ok;
}

EffectResult after_use(BattleContext* c, const EffectArgs& a) {
    const int s = a.int_args[0];
    const auto& pet = c->getPet(s);
    if (c->on_stage[s] != a.int_args[1] || pet.hp <= 0 || pet.soulMark.id != mark) return ok;
    const auto& row = pet.soulMark.args.owned_int_args;
    for (const auto& skill : pet.skills) {
        if (skill.id <= 0 || skill.pp != 0) continue;
        const auto result = g_core->apply_anomaly_checked(c, 1-s, int(AbnormalStatusId::Bleed),
            random_anomaly_duration(), s, row.at(3), ChanceSource::SoulMark);
        if (anomaly_triggered(result)) return ok;
        break;  // 319：流血未真正附加也进补偿分支，多个空槽只尝试一次。
    }
    for (int i = 0; i < 5; ++i) g_core->pp_restore_slot(c, s, c->on_stage[s], i);
    // 先让本次流血被免疫触发的断回合结算，再赋予「未触发」补偿。
    const int mover = a.int_args[2];
    const auto st = c->is_second_mover(mover) ? State::BATTLE_SECOND_ACTION_END
                                               : State::BATTLE_FIRST_ACTION_END;
    Effect fx(mark*100+s, 0, mover, 0, a, seal_next);
    auto node = std::make_unique<ContinuousEffect>(fx, st, mover, 1, c->roundCount);
    node->source_id_ = mark;
    node->once_ = true;
    c->register_soulmark_effect(st, mover, std::move(node));
    return ok;
}

EffectResult enter(BattleContext* c, const SoulNodeArgs& a) {
    const int s = a.owner;
    // 同一回合可能有两次出招。按真实使用者挂一次性节点，空过、换人、被控均不挂。
    c->event_center_.register_watcher(EventType::EVENT_SKILL_USED, s, c->roundCount, 0, false,
        [s](BattleContext* b, const BattleEvent& e) {
            const int mover = e.actor;
            if (mover < 0 || mover > 1) return;
            const auto st = b->is_second_mover(mover) ? State::BATTLE_SECOND_AFTER_ACTION
                                                      : State::BATTLE_FIRST_AFTER_ACTION;
            Effect fx(mark*100+s, 0, mover, 0, EffectArgs(std::vector<int>{s, b->on_stage[s], mover}), after_use);
            auto node = std::make_unique<ContinuousEffect>(fx, st, mover, 1, b->roundCount);
            node->source_id_ = mark;
            node->once_ = true;
            b->register_soulmark_effect(st, mover, std::move(node));
        }, WatcherScope::ON_STAGE, c->watcher_valid_id[s], mark, BattleCallbackCopy::Audited);
    return ok;
}

EffectResult start(BattleContext* c, const SoulNodeArgs& a) {
    const auto& row = c->getPet(a.owner).soulMark.args.owned_int_args;
    g_core->stat_change(c, a.owner, 0, row.at(0));
    g_core->stat_change(c, a.owner, 2, row.at(1));
    return ok;
}

EffectResult finish(BattleContext* c, const SoulNodeArgs& a) {
    const int s = a.owner;
    const auto& row = c->getPet(s).soulMark.args.owned_int_args;
    for (int i = 0; i < 6; ++i) if (c->ability_levels[s][i] > row.at(2)) return ok;
    c->rule_center_.grant_switch_lock(s, mark, 1-s, row.at(4), c->roundCount+1);
    return ok;
}
}
SOUL_PROGRAM(2108, {
    SOUL_NODE(State::OPERATION_ENTER_EXIT_STAGE, &enter, false, false, SoulScope::STAGE, true),
    SOUL_NODE(State::BATTLE_ROUND_START, &start, false, false, SoulScope::STAGE, true),
    SOUL_NODE(State::BATTLE_ROUND_END, &finish, false, false, SoulScope::STAGE, true)
});
