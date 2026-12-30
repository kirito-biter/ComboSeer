#pragma once
#include <fsm/battleContext.h>

// 非通用增伤：伤害翻倍、n 倍、「额外提升」，各自独立相乘（glossary/09 第 18–29 行）。
// 「提升 n%」是通用增伤，写 ws.damage_add_pct 相加，不走这里。
inline void amp_extra(BattleContext* ctx, int owner, int pct) {
    int(&slots)[4] = ctx->ws.damage_add_extra_mul[owner];
    for (int& slot : slots) {
        if (slot == 0) {
            slot = pct;
            return;
        }
    }
    slots[3] = (100 + slots[3]) * (100 + pct) / 100 - 100;   // 四格都占了，和最后一格相乘
}
