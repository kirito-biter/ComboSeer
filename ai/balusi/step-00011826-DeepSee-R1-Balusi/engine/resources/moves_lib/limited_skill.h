#pragma once
#include "common.h"
#include "foe_bound.h"
#include <effects/spirit_lifecycle.h>

// 同方同效果再施放时刷新。EventCenter 的 once 在事件过滤之前消费，
// 故由回调在真正领用时注销。只保存值，不把原对局或可变共享指针带入克隆。
namespace limited_skill {
// 对手的攻击白板。起算看施放方，响应看出招方，切换与断回合看施放方。
inline void nullify_attack(BattleContext* ctx, int owner, int effect, int rounds,
                           EffectWindowKind window = EffectWindowKind::InRounds) {
    ctx->rule_center_.grant_attack_nullify(owner, effect, 1 - owner, rounds,
        ctx->round_effect_start_round(owner, rounds, window), EffectScope::ON_STAGE,
        ctx->round_effect_valid_id[owner]);
}

inline void cancel(BattleContext* ctx, int owner, int effect, EventType type) {
    auto& center = ctx->event_center_;
    for (const auto& [id, w] : center.watchers()) {
        if (w.owner == owner && w.source_effect_id == effect && w.type == type) {
            center.remove_watcher(id);
            return;
        }
    }
}

template<class Fn>
void watch(BattleContext* ctx, int owner, int effect, EventType type,
           WatcherScope scope, int rounds, Fn fn) {
    cancel(ctx, owner, effect, type);
    ctx->event_center_.register_watcher(type, owner, ctx->roundCount, rounds, false,
        [=](BattleContext* c, const BattleEvent& ev) {
            if (fn(c, ev)) cancel(c, owner, effect, type);
        }, scope, ctx->watcher_valid_id[owner], effect, BattleCallbackCopy::Audited);
}

// 只在本次登场和官方回合窗内响应。起点前的事件不消费，重施替换同源监听。
// 外窗本身是回合类效果：在施放方桶里占一条，能被断回合算到；断后监听作废。
// breakable=false 只给 1400：它响应的就是自己被断。
template<class Fn>
void during(BattleContext* ctx, int owner, int effect, std::initializer_list<EventType> types,
            int rounds, Fn fn, bool breakable = true) {
    const int start = ctx->round_effect_start_round(owner, rounds);
    if (breakable) {
        register_round_effect(ctx, State::BATTLE_ROUND_START, owner, effect, rounds, {owner},
            [](BattleContext*, const EffectArgs&) { return EffectResult::kOk; });
    }
    const int epoch = ctx->round_effect_valid_id[owner];
    for (const EventType type : types) {
        watch(ctx, owner, effect, type, WatcherScope::ON_STAGE, start + rounds - ctx->roundCount,
            [=](BattleContext* c, const BattleEvent& ev) {
                if (breakable && c->round_effect_valid_id[owner] != epoch) return true;
                if (c->roundCount >= start) fn(c, ev);
                return false;
            });
    }
}
template<class Fn>
void during(BattleContext* ctx, int owner, int effect, EventType type, int rounds, Fn fn,
            bool breakable = true) {
    during(ctx, owner, effect, {type}, rounds, fn, breakable);
}

// 712、749 的监视窗随被监视者离场或被断。计时仍看施放者的出手次序。
// 与监视触发后的封技是两个独立窗口，不共用来源键。
template<class Fn>
void monitor_foe(BattleContext* ctx, int caster, int effect, int rounds, Fn fn) {
    const int target = 1 - caster;
    const int start = ctx->round_effect_start_round(caster, rounds);
    const int epoch = ctx->round_effect_valid_id[target];
    const auto phase = effect == 1165 ? State::BATTLE_FIRST_MOVE_RIGHT : State::BATTLE_ROUND_START;
    foe_bound::round(ctx, caster, phase, effect, rounds, start, {target},
        [](BattleContext*, const EffectArgs&) { return EffectResult::kOk; });
    watch(ctx, target, effect, EventType::EVENT_SKILL_USED, WatcherScope::ON_STAGE,
          start + rounds - ctx->roundCount, [=](BattleContext* c, const BattleEvent& ev) {
              if (c->round_effect_valid_id[target] != epoch) return true;
              if (c->roundCount >= start) fn(c, ev);
              return false;
          });
}

// 「受到攻击」：对手的攻击技能命中就算，伤害为 0、被护盾吃光也算；「受到伤害」才要真掉血。
// 依据 seer-fight-lab battle-mechanism-findings.md 时点表「受到攻击 | afterHit | 命中即触发，伤害为 0 也算」。
// 掉血的在扣血时响应；没掉血的等攻击结算完、还活着才补一次。两个事件挂同一个回调，由 attacked 判这次算不算。
inline constexpr std::initializer_list<EventType> kAttackedEvents{
    EventType::EVENT_TAKE_DAMAGE, EventType::EVENT_ATTACK_RESOLVED};
inline bool attacked(BattleContext* c, const BattleEvent& ev, int self, int effect) {
    if (!c || ev.target != self || ev.actor != 1 - self) return false;
    std::any& landed = c->getPet(self).on_stage_storage[992910000 + effect];
    const int seq = c->skill_use_seq[ev.actor];
    if (ev.type == EventType::EVENT_ATTACK_RESOLVED)
        return c->getPet(self).hp > 0 && any_int_or(landed, -1) != seq;
    if (ev.damage_kind != static_cast<int>(DamageKind::NORMAL) || ev.amount <= 0) return false;
    landed = seq;
    return true;
}

// 词条319。实际事件在原时点处理。没有对应事件的回合，在回合末补一次。
// 轮次随在场者保存，重施用新一代覆盖旧窗口，断回合由技能桶正常作废。
// 对局克隆支持 pair<int,int>，依次记录生效代次和响应轮次。
using ResponseWindow = std::pair<int, int>;
inline ResponseWindow& response(BattleContext* c, int owner, int effect) {
    auto& cell = c->getPet(owner).on_stage_storage[992900000 + effect];
    if (!cell.has_value()) cell = ResponseWindow{0, -1};
    return std::any_cast<ResponseWindow&>(cell);
}
inline void responded(BattleContext* c, int owner, int effect) {
    response(c, owner, effect).second = c->roundCount;
}
template<class Fn>
void otherwise(BattleContext* ctx, int owner, int effect, int rounds,
               std::vector<int> payload, Fn, EffectWindowKind kind = EffectWindowKind::InRounds) {
    auto& record = response(ctx, owner, effect);
    const int first = ctx->round_effect_start_round(owner, rounds, kind);
    payload.insert(payload.begin(), {owner, effect, first, ++record.first});
    const auto install = kind == EffectWindowKind::NextRounds ? register_next_rounds_effect : register_round_effect;
    install(ctx, State::BATTLE_ROUND_END, owner, effect, rounds, std::move(payload),
        [](BattleContext* c, const EffectArgs& a) {
            const int* v = a.int_args;
            const auto& w = response(c, v[0], v[1]);
            if (c->roundCount >= v[2] && w.first == v[3] && w.second != c->roundCount)
                Fn{}(c, v[0], 1 - v[0], v + 4);
            return EffectResult::kOk;
        });
}

// 1702 / 1911 / 1937：只有己方紧接着的那次登场能领取；阵亡、驱逐同样消耗。
template<class Fn>
void on_active_switch(BattleContext* ctx, int owner, int effect, Fn give) {
    watch(ctx, owner, effect, EventType::EVENT_ENTER_STAGE, WatcherScope::TEAM, 0,
        [=](BattleContext* c, const BattleEvent& ev) {
            if (ev.actor != owner) return false;
            if (ev.switch_cause == static_cast<int>(SwitchCause::ACTIVE)) give(c);
            return true;
        });
}
} // namespace limited_skill
