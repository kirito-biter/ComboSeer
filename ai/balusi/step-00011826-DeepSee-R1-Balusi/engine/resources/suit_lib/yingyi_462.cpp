//
//
// 官方全文（equip.bytes desc + suit.bytes id=462；与 B站《机制解析—影翼裁决》互证）：
//   背包内所有精灵攻击、特攻+60、速度+80，造成的攻击伤害提升40%；
//   登场首回合若自身未被击败则自身每损失10%的体力，获得50点护罩，最高300点，
//   然后自身每有50点护罩本次在场自身造成的攻击伤害提升10%，最高提升40%；
//   回合开始时，若自身没有护罩，则自身受到的固定伤害、百分比伤害减少5%，
//   自身的体力值每下降15%，效果提升5%，最高25%（仅限赛尔与赛尔间对战）
//
// 官方细则（B站专栏）：
//   · 增伤均为**加法**计算（套装最多 40+40=80% 通用增伤）——本实现的常驻 40% 走
//     `ws.damage_add_pct`（通用增伤加算槽，由 ROUND_START 节点每回合写入，
//     ws 回合重置天然防累积），与其它通用增伤在同一个除法里合并。
//   · 减粉效果均为**乘法**计算。
//   · 登场首回合在「未被击败」按缺血档位授罩，按授罩后的总量锁定本次在场增伤。
//     on_stage_storage 随下场清空，护罩此后被消耗不降低已取得的增伤。
//
// 生命周期：所有条目随激活展开为 TEAM 常驻（全队、整场、不可抹除/屏蔽）——
// 见 suit_reg.h / suit.h 的套装纪律注释。

#include "common.h"

namespace {

constexpr int kSuitYingyi = 462;

// plugin_storage 键（战斗级，clearAllEffects 清）：减粉条目只装一次 + 各方"本回合无护罩"标记。
constexpr int kEntryBonus = 462;  // on_stage_storage，每次在场独立
constexpr int kPinkEntryInstalledKey = 46201;   // bool：粉伤管线减粉条目是否已装
constexpr int kPinkReduce = 46210;              // on_stage_storage → int：本回合减粉百分比，回合开始时定

// 每回合开始时按当时的护罩和体力定下本回合减粉档位（派单 42，照 seer-fight-lab 套装篇
// 「回合开始时不同剩余体力的折算抗性」；回合内体力再掉、护罩再变都不改档）。
EffectResult suit_462_round_start(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }

    // ① 常驻增伤 40%（加法通用增伤槽；ws 每回合 reset，本节点每回合重写）。
    ElfPet& host = on_stage_pet(ctx, owner);
    const auto bonus = host.on_stage_storage.find(kEntryBonus);
    ctx->ws.damage_add_pct[owner] += 40 + (bonus == host.on_stage_storage.end()
        ? 0 : any_int_or(bonus->second));

    // ② 减 5% 起，体力每下降 15% 提升 5%，最高 25%；有护罩则本回合不减。
    const int max_hp = resolve_pet_max_hp(host);
    host.on_stage_storage[kPinkReduce] = host.hood_bank_.total() != 0 || max_hp <= 0
        ? 0 : std::min(25, 5 + (max_hp - host.hp) * 100 / max_hp / 15 * 5);

    // ③ 粉伤管线减粉条目：只装一次（TEAM 常驻，激活后首回合首节点顺手安装）。
    //    ⚠️ 条目本体**不含**套装身份判定——它查的是在场精灵身上的本回合档位，
    //    回合中途换上来的精灵没有档位，不减。
    if (!ctx->plugin_storage.count(kPinkEntryInstalledKey + owner)) {
        ctx->plugin_storage[kPinkEntryInstalledKey + owner] = true;
        // 减粉走**承受方**桶（REDUCE_EXTRA，乘法）——与技能特效免减同一阶段。
        ctx->register_pink_damage_effect(
            PinkDamagePhase::REDUCE_EXTRA,
            owner,
            [](BattleContext* pctx, int bucket_owner) {
                if (!pctx) {
                    return;
                }
                PinkDamageResolved& pink = pctx->resolvedPink;
                if (pink.target < 0 || pink.target > 1 || bucket_owner != pink.target) {
                    return;
                }
                if (pink.final <= 0) {
                    return;
                }
                const auto& stage = on_stage_pet(pctx, pink.target).on_stage_storage;
                const auto reduce = stage.find(kPinkReduce);
                if (reduce == stage.end()) {
                    return;   // 本回合开始时不在场
                }
                // 乘法免减，舍去剩余量的小数。
                pink.final = pink.final * (100 - any_int_or(reduce->second)) / 100;
            },
            EffectScope::TEAM
        );
    }
    return EffectResult::kOk;
}

EffectResult suit_462_unbeaten(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) return EffectResult::kOk;
    const int owner = resolve_owner_from_args(ctx, args);
    auto& host = on_stage_pet(ctx, owner);
    const int cap = resolve_pet_max_hp(host);
    if (cap <= 0 || host.hp <= 0 || host.on_stage_storage.count(kEntryBonus))
        return EffectResult::kOk;
    const int tenths = static_cast<int>(10LL * (cap - host.hp) / cap);
    if (tenths > 0)
        host.hood_bank_.add(0, std::min(6, tenths) * 50, kSuitYingyi, 0);
    host.on_stage_storage[kEntryBonus] = std::min(4, host.hood_bank_.total() / 50) * 10;
    return EffectResult::kOk;
}
}  // namespace

SUIT_PROGRAM(kSuitYingyi,
             SoulMarkNodeRef(State::BATTLE_ROUND_START, &suit_462_round_start,
                             /*once=*/false, /*early=*/false),
             // 《影翼裁决》及《时点一览》§10：沉默、吸取等先结算，中断轮也有未被击败判定。
             SoulMarkNodeRef(State::BATTLE_NEW_DEFEAT_MECHANISM, &suit_462_unbeaten))
