// 1252 写的是“造成的伤害为…倍”，按伤害倍率处理，避免用威力重算引入差额。
#include "common.h"

// ── 1252 —— 自身体力低于1/{0}时伤害{1}倍，低于1/{2}时{3}倍（深档优先）──
// int_args = [owner, target, denom1, mult1, denom2, mult3]（args_num=4）。
EffectResult effect_1252_hp_tier_power(BattleContext* ctx, const EffectArgs& args) {
    EFFECT_ARG_GUARD(ctx != nullptr, 1252, args, "需要 ctx");
    EFFECT_ARG_GUARD(args.int_args != nullptr && args.int_count >= 6, 1252, args,
                     "1252 布局=[owner,target,denom1,mult1,denom2,mult3]");
    const int self = args.int_args[0];
    const int denom1 = args.int_args[2];
    const int mult1 = args.int_args[3];
    const int denom2 = args.int_args[4];
    const int mult3 = args.int_args[5];
    EFFECT_ARG_GUARD(self >= 0 && self <= 1, 1252, args, "owner 越界");
    EFFECT_ARG_GUARD(denom1 > 0 && denom2 > 0 && mult1 > 0 && mult3 > 0, 1252, args,
                     "需要 分母/倍率 > 0");
    const int max_hp = max_hp_of(ctx, self);
    const int hp = ctx->getPet(self).hp;
    int mult = 0;
    if (1LL * hp * denom2 < max_hp) {
        mult = mult3;   // 深档优先
    } else if (1LL * hp * denom1 < max_hp) {
        mult = mult1;
    }
    if (mult > 0) {
        ctx->ws.damage_add_pct[self] += 100.0f * (mult - 1);
    }
    return EffectResult::kOk;
}

SKILL_EFFECT(1252, effect_1252_hp_tier_power)
