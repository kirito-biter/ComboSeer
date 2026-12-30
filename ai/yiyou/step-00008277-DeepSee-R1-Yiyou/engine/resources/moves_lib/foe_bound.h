#pragma once
#include <fsm/battleContext.h>

// 时长、断回合和换人跟受术者，起算和伤害归因仍看施放者。
// 依据见 seer-fight-lab 各篇的绑定栏（嬴政 M2-4、薇尔诗 M1-2 等）。
namespace foe_bound {
inline void round(BattleContext* c, int self, State st, int id, int rounds, int start,
                  std::vector<int> ints, EffectFn fn) {
    const int foe = 1 - self;
    Effect e(id, 0, foe, rounds, EffectArgs(std::move(ints)), fn);
    auto ce = std::make_unique<ContinuousEffect>(e, st, foe, rounds, start);
    ce->source_id_ = id;
    c->register_skill_effect(st, foe, std::move(ce));
}

// 结算时要能认出盔来自谁。直接给施放方 TEAM 回合票仍会被 clear_round_type
// 删掉，还会让施放方凭空多出一个可断效果。真正的回合窗挂在对手的技能桶里，
// 每轮只给该方这次操作发一张响应票，未使用的轮末收回。重复使用按原覆盖键刷新。
inline EffectResult arm(BattleContext* c, const EffectArgs& a) {
    const auto* v = a.int_args;
    const int self = v[0], foe = 1 - self, id = v[1], start = v[4];
    if (c->roundCount < start) return EffectResult::kOk;
    const auto kind = static_cast<SealKind>(v[2]);
    const int handle = c->rule_center_.grant_seal(self, -1, id, foe, kind, 1, 0, v[3],
        EffectScope::TEAM,
        [foe, stage = c->watcher_valid_id[foe], epoch = c->round_effect_valid_id[foe]]
        (BattleContext* b, int, int, bool) {
            return b->watcher_valid_id[foe] == stage && b->round_effect_valid_id[foe] == epoch;
        });
    // 只回收本次句柄。清理动作本身不算作回合类，换人或被断也要执行。
    const auto end = State::BATTLE_ROUND_END;
    Effect cleanup(id, 0, foe, 0, EffectArgs(std::vector<int>{handle}),
        [](BattleContext* b, const EffectArgs& p) {
            b->rule_center_.revoke(p.int_args[0]);
            return EffectResult::kOk;
        });
    auto node = std::make_unique<ContinuousEffect>(cleanup, end, foe, 1, c->roundCount);
    node->scope_ = EffectScope::TEAM;
    c->register_skill_effect(end, foe, std::move(node));
    return EffectResult::kOk;
}
inline void seal(BattleContext* c, int self, int id, SealKind kind, int rounds,
                 bool penetrable, int start) {
    if (rounds <= 0) return;
    // 星合等下一轮起效的封攻，在对方本轮出手前重施时会覆盖旧登记。
    // 如果本轮仍在上一次的窗口内，保留本轮，截止日仍按新招计算。
    if (kind == SealKind::SEAL_ATTACK && start > c->roundCount) {
        const int foe = 1 - self;
        for (const auto& [key, prior] : c->skills_effects.at(State::BATTLE_FIRST_BEFORE_SKILL_HIT, foe)) {
            if (prior->source_id_ != id || prior->getEffectId() != id ||
                prior->valid_id_ != c->round_effect_valid_id[foe] ||
                prior->getRegisteredRound() > c->roundCount || prior->isExpired(c->roundCount)) continue;
            rounds += start - c->roundCount;
            start = c->roundCount;
            break;
        }
    }
    const std::vector<int> args{self, id, static_cast<int>(kind), penetrable, start};
    // 1097 的封攻和封属可以同时生效，不能占同一时点同一键。
    if (kind == SealKind::SEAL_ATTACK) {
        for (State st : {State::BATTLE_FIRST_BEFORE_SKILL_HIT, State::BATTLE_SECOND_BEFORE_SKILL_HIT})
            round(c, self, st, id, rounds, start, args, arm);
    } else {
        round(c, self, State::BATTLE_ROUND_START, id, rounds, start, args, arm);
        if (start == c->roundCount) arm(c, EffectArgs(args));
    }
}
inline void in_rounds(BattleContext* c, int self, int id, SealKind kind, int n, bool penetrable) {
    seal(c, self, id, kind, n, penetrable,
         c->currentState < State::BATTLE_FIRST_ACTION_START ? c->roundCount :
         c->round_effect_start_round(self, n));
}
// 次数窗没有自然到期轮。用受术者的本次登场、断回合版本同时限制响应，
// 并在失效时撤掉票，不能让“是否正被封属”的查询读到过期条目。
inline void counted(BattleContext* c, int self, int id, SealKind kind, int n, bool penetrable) {
    const int foe = 1 - self;
    const int handle = c->rule_center_.grant_seal(self, -1, id, foe, kind, n, 0, penetrable,
        EffectScope::TEAM,
        [foe, stage = c->watcher_valid_id[foe], epoch = c->round_effect_valid_id[foe]]
        (BattleContext* b, int, int, bool) {
            return b->watcher_valid_id[foe] == stage && b->round_effect_valid_id[foe] == epoch;
        });
    for (auto type : {EventType::EVENT_BREAK, EventType::EVENT_ENTER_STAGE}) {
        auto& events = c->event_center_;
        for (const auto& [key, w] : events.watchers()) {
            if (w.owner == foe && w.source_effect_id == id && w.type == type) {
                events.remove_watcher(key);
                break;
            }
        }
        events.register_watcher(type, foe, c->roundCount, 0, false,
            [foe, handle, type, stage = c->watcher_valid_id[foe], epoch = c->round_effect_valid_id[foe]]
            (BattleContext* b, const BattleEvent& ev) {
                // 同一招先断后封（976），不能被延迟送达的上一次断回合撤销。
                if ((type == EventType::EVENT_BREAK ? ev.target : ev.actor) == foe &&
                    (b->round_effect_valid_id[foe] != epoch || b->watcher_valid_id[foe] != stage))
                    b->rule_center_.revoke(handle);
            }, WatcherScope::TEAM, 0, id, BattleCallbackCopy::Audited);
    }
}
} // namespace foe_bound
