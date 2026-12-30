#pragma once
#include <algorithm>
#include <fsm/battleContext.h>

// 吸取体力的唯一结算口，内核原语与插件共用。
// seer-fight-lab《术语一览·一》「吸血」：对对手的伤害与自己的恢复各自结算。
// 伤害吃抗性、护罩、免疫；恢复按应吸的量，只受自己的增疗、减疗、封回血影响。
namespace absorb_hp {
struct Result {
    int lost = 0;         // 对手实际减少的体力
    bool immune = false;  // 对手免疫了这段粉伤；被护罩吃完不算
    bool down = false;    // 对手早已阵亡或消逝，本次没有吸取
};
template <class Hurt, class Heal>
Result settle(BattleContext* ctx, int target, int recover, Hurt&& hurt, Heal&& heal) {
    Result out;
    const auto& foe = ctx->getPet(target);
    if (foe.hp > 0) {
        const auto saved = ctx->resolvedPink;
        ctx->resolvedPink = PinkDamageResolved{};
        const int before = foe.hp;
        hurt();
        out.lost = std::max(0, before - foe.hp);
        const auto& r = ctx->resolvedPink;
        if (r.raw <= 0) ctx->resolvedPink = saved;   // 没进粉伤管线（真伤、臣服、攻击无效）
        else out.immune = !out.lost && r.target == target && r.final <= 0
                          && r.absorbed <= 0 && r.true_damage <= 0;
    } else {
        // 术语一：体力为 0 但还没登记阵亡时仍结算恢复；已阵亡或消逝的没有可吸对象。
        const int slot = ctx->on_stage[target];
        if (foe.id < 0 || slot < 0 || slot >= 6 || ctx->pet_death_notified[target][slot]
            || ctx->is_vanished(target, slot)) {
            out.down = true;
            return out;
        }
    }
    if (recover > 0) heal(recover);
    return out;
}
}  // namespace absorb_hp
