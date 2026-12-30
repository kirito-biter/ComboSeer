#pragma once
#include "limited_skill.h"
#include <limits>

// 855 / 1793：只在对手一次实际攻击伤害后结算。证据见 docs/fix-36.md，
//
// 词条 598：一招连击共用一次攻击结算，属性直伤和额外行动不消耗次数。
namespace next_attack {
inline int taken(BattleContext* c, int owner, const BattleEvent& e) {
    if (e.target != owner || e.actor != 1 - owner || e.amount <= 0 ||
        e.damage_kind != int(DamageKind::NORMAL) ||
        (e.state != int(State::BATTLE_FIRST_ATTACK_DAMAGE) &&
         e.state != int(State::BATTLE_SECOND_ATTACK_DAMAGE)) ||
        c->ws.skill_type_view[e.actor] == int(SkillType::Attribute)) return 0;
    // 事件报实扣。落血记录是过盾后、截到剩余体力之前的值，恢复体力不改这条记录。
    const auto& hit = c->last_landed_hit[owner][c->on_stage[owner]];
    if (hit.valid && hit.actor == e.actor && hit.kind == e.damage_kind &&
        hit.state == e.state && hit.round == c->roundCount)
        return hit.amount;
    return e.amount;
}

// 再次施放替换比例，离场直接清除。重新挂回满时也把已有的反馈排在其后。
inline void arm_reflect(BattleContext* c, int owner, int pct) {
    c->getPet(owner).on_stage_storage[855] = pct;
    limited_skill::watch(c, owner, 855, EventType::EVENT_TAKE_DAMAGE, WatcherScope::ON_STAGE, 0,
        [owner, pct, epoch = c->watcher_valid_id[owner]](BattleContext* ctx, const BattleEvent& e) {
            // 致死信号的同步派发可能先于常规在场版本检查。
            if (epoch != ctx->watcher_valid_id[owner]) return true;
            const int amount = taken(ctx, owner, e);
            if (!amount) return false;
            ctx->getPet(owner).on_stage_storage.erase(855);
            const auto back = static_cast<int64_t>(amount) * pct / 100;
            if (back > std::numeric_limits<int>::max()) throw std::overflow_error("855 反馈量溢出");
            if (back > 0 && ctx->getPet(e.actor).hp > 0)
                g_core->deal_true_damage(ctx, e.actor, static_cast<int>(back), owner);
            return true;
        });
}
} // namespace next_attack
