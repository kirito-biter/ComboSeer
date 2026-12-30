#pragma once

#include <fsm/battleContext.h>

// 能否**主动**切换精灵。
//
// 官方 effect_des kind=2：
//   19 瘫痪「控制类异常状态，**限制类**异常状态，该状态下精灵无法行动、**主动切换**」
//   32 凝滞「弱化类异常状态，**限制类**异常状态，该状态下精灵**无法切换**，同时免疫受到的控制类异常状态」
// 魇昧(44)也归限制类，但本轮不实现操作封锁；这里只查询实际锁主动切换的异常。
//
// ⚠️ 只拦**主动**切换：死后换宠（必须补位，否则对局卡死）走 `is_forced=true` 绕过。
// ⚠️ 与 `ElfPet::is_locked` 无关，别混：那个是 pet 级"能否被换**上场**"
//    （语义方向相反）。目前"限制切换"的两个来源：锁切换异常（凝滞 32 / 瘫痪 19）与
//    **回合类锁切票**（RuleCenter SWITCH_LOCK，「下N回合无法主动切换精灵」族，
//    2026-09-20 莫塔里安第五技能接入）——两条独立来源，同在下面这个函数里查。
inline bool is_active_switch_blocked(const BattleContext* ctx, int robot_id) {
    if (!ctx || robot_id < 0 || robot_id > 1) {
        return false;
    }
    // ① 实际锁主动切换的异常（凝滞 / 瘫痪）
    for (int status_id = 0; status_id <= kOfficialAbnormalStatusMaxId; ++status_id) {
        if (!abnormal_status_blocks_active_switch(static_cast<AbnormalStatusId>(status_id))) {
            continue;
        }
        if (ctx->has_active_abnormal_status(robot_id, status_id)) {
            return true;
        }
    }
    // ② 回合类锁切票（RuleCenter SWITCH_LOCK：莫塔里安第五技能"下1回合令对手无法主动切换"）
    return ctx->rule_center_.is_switch_locked(robot_id, ctx->roundCount);
}
