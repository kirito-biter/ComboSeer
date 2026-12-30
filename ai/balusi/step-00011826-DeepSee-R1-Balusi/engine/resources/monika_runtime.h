#ifndef MONIKA_RUNTIME_H
#define MONIKA_RUNTIME_H

#include <algorithm>
#include <fsm/battleContext.h>

// 圣光莫妮卡（神谕 3711）运行时 —— 魂印/技能共享 int 发布槽（跨 dylib 纪律同 oracle）。
// 口径（effect_icon 2072 / effect 2492，boss 有效 + 语料 idx=94）：
//   宁界之律 = 自身 0..5；出战至少 4；回合末分支消耗；不受 PP 限制 gate。
//   琼华之庇 = per-pet 层数（0..4，跟被加庇精灵走：换下保留、阵亡清除）；每层使
//     该宠被对手清 PP 时保留 1 点。每个空技能槽的攻守修正不按庇层数再乘。
//   最优系别 = 到期回合号（roundCount <= until 时伤害快照取候选最优）。
//   自然祝福 = **未神谕旧资源**（effect_icon 963 / effect 1287），0..4、下场清零——
//     旧技能族效果 1382/1383/1384/1385 专用。**与宁界之律互不相通**（用户 2026-09-25
//     口径：旧自然祝福不能和新的律混用，旧技能效果字面操作自然祝福）。
constexpr int kMoniPubLv = 4693000;      // + side
constexpr int kMoniPubBi = 4693100;      // + side
constexpr int kMoniPubOptUntil = 4693200;// + side：最优系别视图生效至该回合（含）
constexpr int kMoniPubNz = 4693300;      // + side：自然祝福（旧资源，0..4）
constexpr int kMoniBiPrioUntilBase = 4693400; // + 对手 side：琼华之庇触发后先制失效到期回合
constexpr int kMoniProtectBase = 4693600;   // + side：满律对应的场下保护票
constexpr int kMoniInstallBase = 4693500;    // + side：per-battle 回调安装标记

inline int moni_pub_get(const std::map<int, std::any>& store, int key) {
    auto it = store.find(key);
    if (it == store.end()) {
        return 0;
    }
    const int* v = std::any_cast<int>(&it->second);
    return v ? *v : 0;
}

inline void moni_pub_set(std::map<int, std::any>& store, int key, int value) {
    store[key] = value;
}

// 487 五道在达到和消耗时立即切换。只撤本魂印的票，保留其他保护来源。
inline void moni_set_law(BattleContext* ctx, int side, int value) {
    auto& store = ctx->plugin_storage;
    const int lv = std::clamp(value, 0, 5);
    moni_pub_set(store, kMoniPubLv + side, lv);
    // 有律就能选 0 PP 的招：登场得律后的第一次选招就要生效，等回合开始再写会晚一回合。
    if (ctx->getPet(side).soulMark.id == 2492) ctx->ignore_pp[side] = lv > 0;
    const int ticket = moni_pub_get(store, kMoniProtectBase + side);
    if (lv == 5 && !ticket) {
        moni_pub_set(store, kMoniProtectBase + side,
                     ctx->rule_center_.grant_off_field_protect(side, 2492, side));
        ctx->ws.optimal_elem_rounds[side] = 2;   // 2 = 攻守都按最优系别
    } else if (lv < 5 && ticket) {
        ctx->rule_center_.revoke(ticket);
        store.erase(kMoniProtectBase + side);
        ctx->ws.optimal_elem_rounds[side] =
            ctx->roundCount <= moni_pub_get(store, kMoniPubOptUntil + side);
    }
}

inline bool moni_slot_alive(const BattleContext* ctx, int side, int slot) {
    if (!ctx || side < 0 || side > 1 || slot < 0 || slot >= 6) {
        return false;
    }
    const ElfPet& p = ctx->seerRobot[side].elfPets[slot];
    return p.hp > 0 && !ctx->is_vanished(side, slot);
}

inline int moni_bi_layers(const BattleContext* ctx, int side, int slot) {
    if (!moni_slot_alive(ctx, side, slot)) {
        return 0;
    }
    const int n = ctx->pp_retain_pet[side][slot];
    return n > 0 ? n : 0;
}

inline int moni_bi_active_layers(const BattleContext* ctx, int side) {
    if (!ctx || side < 0 || side > 1) {
        return 0;
    }
    return moni_bi_layers(ctx, side, ctx->on_stage[side]);
}

inline int moni_bi_total(const BattleContext* ctx, int side) {
    int sum = 0;
    for (int s = 0; s < 6; ++s) {
        sum += moni_bi_layers(ctx, side, s);
    }
    return sum;
}

inline void moni_bi_sync_pub(BattleContext* ctx, int side) {
    if (!ctx || side < 0 || side > 1) {
        return;
    }
    moni_pub_set(ctx->plugin_storage, kMoniPubBi + side, moni_bi_total(ctx, side));
}

inline int moni_bi_add(BattleContext* ctx, int side, int slot, int delta = 1) {
    if (!moni_slot_alive(ctx, side, slot)) {
        return 0;
    }
    int n = ctx->pp_retain_pet[side][slot] + delta;
    if (n < 0) n = 0;
    if (n > 4) n = 4;
    ctx->pp_retain_pet[side][slot] = n;
    moni_bi_sync_pub(ctx, side);
    return n;
}

inline void moni_bi_clear(BattleContext* ctx, int side, int slot) {
    if (!ctx || side < 0 || side > 1 || slot < 0 || slot >= 6) {
        return;
    }
    ctx->pp_retain_pet[side][slot] = 0;
    moni_bi_sync_pub(ctx, side);
}

inline void moni_bi_clear_dead(BattleContext* ctx, int side) {
    if (!ctx || side < 0 || side > 1) {
        return;
    }
    bool touched = false;
    for (int slot = 0; slot < 6; ++slot) {
        if (ctx->pp_retain_pet[side][slot] != 0 && !moni_slot_alive(ctx, side, slot)) {
            ctx->pp_retain_pet[side][slot] = 0;
            touched = true;
        }
    }
    if (touched) {
        moni_bi_sync_pub(ctx, side);
    }
}

#endif // MONIKA_RUNTIME_H
