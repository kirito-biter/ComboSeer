#ifndef DIWANG_RUNTIME_H
#define DIWANG_RUNTIME_H

// 混沌地王莱茵哈特（神谕 3516）运行时 —— 魂印侧（soul_lib/hundun_diwang_2411.cpp）
// 与技能侧（moves_lib/hundun_diwang_skills.cpp）共享的嶂/蛊层数。
//
// ⚠️ 跨 dylib 纪律（oracle_runtime.h 同款）：跨魂印/技能两侧共享的状态一律走 int 发布槽。
//
// 口径（effect_icon 1985 / effect 2411 官方全文 + 语料 idx=190 解析）：
//   嶂留在莱茵哈特身上，只有其他精灵获得承伤增幅。
//   蛊按携带者槽位保存。恢复体力不减少只数，逐只登记当轮已触发次数。

#include <algorithm>
#include <any>
#include <fsm/battleContext.h>

constexpr int kDiwangPubZhang = 4691000;   // + side：封邪之嶂层数（0..4）
constexpr int kDiwangPubGu = 4691100;
constexpr int kDiwangPubGuCap = 4691200;
constexpr int kDiwangGuRound = 4691300;
constexpr int kDiwangGuHealDmg = 40;
constexpr int kDiwangGuLimit = 4;
constexpr int kDiwangShieldUnit = 400;     // 魂印盾单位（阶段末 盾值=400 正整数倍 → 种蛊）

inline int diwang_pub_get(const std::map<int, std::any>& store, int key) {
    auto it = store.find(key);
    if (it == store.end()) {
        return 0;
    }
    const int* v = std::any_cast<int>(&it->second);
    return v ? *v : 0;
}

inline void diwang_pub_set(std::map<int, std::any>& store, int key, int value) {
    store[key] = value;
}

// 每个键段包含双方各六个槽。种蛊和第五技均读当前携带者，死亡结算遍历全队。
inline int diwang_gu_key(int base, int side, int slot) {
    return base + 2 * slot + side;
}

inline int diwang_gu_count(BattleContext* ctx, int side) {
    return diwang_pub_get(ctx->plugin_storage,
                          diwang_gu_key(kDiwangPubGu, side, ctx->on_stage[side]));
}

inline void diwang_plant_gu(BattleContext* ctx, int side, int count) {
    const int key = diwang_gu_key(kDiwangPubGu, side, ctx->on_stage[side]);
    diwang_pub_set(ctx->plugin_storage, key,
                   std::min(kDiwangGuLimit, diwang_gu_count(ctx, side) + count));
}

inline void diwang_add_zhang(BattleContext* ctx, int owner) {
    const int key = kDiwangPubZhang + owner;
    diwang_pub_set(ctx->plugin_storage, key, std::min(4, diwang_pub_get(ctx->plugin_storage, key) + 1));
}

#endif // DIWANG_RUNTIME_H
