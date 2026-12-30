#include <utils/sbs_rand.h>
// E8 · 递增/随机威力族批产（2026-09-29，工单：docs_local/docs/05-任务清单/E组批量效果工单.md E8）
//
// 家族成员（effect_info 模板 × args_num）：
//   604（4 参 [lo, hi, step, cap]）"威力随机，随机范围{0}-{1}，连续使用每次威力提升{2}，
//       最高提升至{3}" —— 圣水灵光闪 16204 [150,300,30,300]（威力 0，全凭 604 提供威力）、
//       火之奇决 19829、安达里士 19948 等 39 技。
//   696（3 参 [pct, step, cap]）"暴击率提升{0}%，每次使用额外提升{1}%，最高概率{2}%"
//       —— 天王圣剑斩 16886 [20,10,100]、幻生幻灭冲 19247、宁屹浅沫光 19922 等 37 技。
//
// 动工三查（2026-09-29）：内核 skills.cpp/battle_primitives.cpp 无 604/696 硬编码；
// moves_lib 无既有 SKILL_EFFECT —— 真缺口。
//
// 落点：
// ★ 604 = `ws.skill_power_view[owner]` 变威力通道（SkillView 写入即打"变威力"标记，
//   伤害管线前以当前状态重算覆盖，battleWorkspace.h §SkillView）。SKILL_EFFECT 时点写
//   即惠及本次攻击（重算在时点桶之后）——与 795 递增增伤同刻。威力值 = min(rand[lo,hi]
//   + step×(uses-1), cap)。同 9，换用其他技能即断连（15318）。
//   rand 消耗一次（威力域随机，非概率事件，
//   不走概率闸门，与伤害浮动同性质）。
// 696 在选择期写本次暴击率，掷点发生在命中效果前。用技事件才计次数，
// 不把未能行动、队友或下一招计入本招。选择期路由见 add03_2370.sql。
#include "limited_skill.h"
#include <array>
#include <memory>
#include <vector>

namespace {

constexpr int k604UsesKeyBase = 94060400;   // plugin_storage：604 每用计数（按 side 偏移）
// 同一方每次真正用招，skill_use_seq 递增。改用别招或换人后不得继承连用档位。
int consecutive_uses(BattleContext* ctx, int owner) {
    const int slot = ctx->executing_skill_slot(owner);
    if (slot < 0 || slot >= 5) return 1;
    const int id = ctx->getPet(owner).skills[slot].id;
    const int seq = ctx->skill_use_seq[owner];
    using Last = std::array<int, 3>;
    auto& history = ctx->plugin_storage[k604UsesKeyBase + 2 + owner];
    auto& count = ctx->plugin_storage[k604UsesKeyBase + owner];
    const auto* prev = std::any_cast<Last>(&history);
    if (prev && *prev != Last{ctx->watcher_valid_id[owner], id, seq - 1}) count = 0;
    history = Last{ctx->watcher_valid_id[owner], id, seq};
    const int uses = any_int_or(count) + 1;
    count = uses;
    return uses;
}

// ── 604 —— 威力随机 + 连用递增 + 封顶（变威力通道）────────────────────────────
EffectResult effect_604_random_power_ramp(BattleContext* ctx, const EffectArgs& args) {
    EFFECT_ARG_GUARD(ctx != nullptr, 604, args, "需要 ctx");
    EFFECT_ARG_GUARD(args.int_count >= 6, 604, args, "需要 [owner,target,lo,hi,step,cap]");
    const int owner = args.int_args[0];
    const int lo = args.int_args[2];
    const int hi = args.int_args[3];
    const int step = args.int_args[4];
    const int cap = args.int_args[5];
    EFFECT_ARG_GUARD(owner >= 0 && owner <= 1, 604, args, "owner 越界");
    EFFECT_ARG_GUARD(lo >= 0 && hi >= lo && step >= 0 && cap >= lo, 604, args,
                     "参数域非法（要求 0<=lo<=hi、step>=0、cap>=lo）");
    const int uses = consecutive_uses(ctx, owner);
    const int ramp = step * (uses - 1);
    int power = choose_skill_range(*ctx, 604, 0, owner, args.int_args[1], lo, hi, ChanceSingleton::SkipDraw) + ramp;
    if (power > cap) {
        power = cap;   // "最高提升至{3}"——封顶随机+递增的总威力
    }
    ctx->ws.skill_power_view[owner] = power;   // 写入即触发变威力重算（本次攻击生效）
    return EffectResult::kOk;
}

EffectResult effect_696_crit_rate_ramp(BattleContext* ctx, const EffectArgs& args) {
    EFFECT_ARG_GUARD(args.int_count >= 5, 696, args, "缺首发、步长、上限");
    const int s = args.int_args[0], slot = ctx->roundChoice[s][1];
    if (slot < 0 || slot >= 5) return EffectResult::kOk;
    const int move = ctx->getPet(s).skills[slot].id;
    const int key = 94069600 + move;
    const int uses = any_int_or(ctx->getPet(s).on_stage_storage[key]);
    const int rate = std::min(args.int_args[2] + uses * args.int_args[3], args.int_args[4]);
    ctx->ws.crit_rate_add[s] += rate;
    limited_skill::watch(ctx,s,696,EventType::EVENT_SKILL_USED,WatcherScope::ON_STAGE,1,
        [s,move,key](BattleContext* c,const BattleEvent& ev) {
            if (ev.actor != s || ev.skill_id != move) return false;
            auto& count = c->getPet(s).on_stage_storage[key];
            count = any_int_or(count) + 1;
            return true;
        });
    return EffectResult::kOk;
}

}  // namespace

SKILL_EFFECT(604, effect_604_random_power_ramp);
SKILL_EFFECT(696, effect_696_crit_rate_ramp);
