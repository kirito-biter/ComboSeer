// J81 · 概率施加/死亡接棒族 —— 1424×15 / 1319×16（2026-10-03，worktree ../agents/j81）
//
// 家族语义（effect_info 官方模板 + 载体切片 + 4399 文本核对）：
//
// 1424（args_num=2）"{0}%令对手{1}，自身处于能力提升状态时概率翻倍"：
//   - 申报制异常（J3/J14 口径）；翻倍判据 = **自身**任一正槽（1274 镜像：它判对手
//     负槽）；掷点前求值、封顶 100；
//
//     场景可对翻倍梯度做无随机断言。
//   - 实例：灰烬 36467 [1424]|[50,2]（物5 纯链 50% 烧伤）。
// 1319（args_num=6）"自身下次被击败后下一只出场的精灵{0}"：
//   - {0} 吞尾 = **语义序六槽向量**（4399 黑死魔能"自身被击败后下一只出场的精灵
//     攻击+2、防御+2" ↔ 切片 [2,2,0,0,0,0]；广寒天威尾 [2,0,2,0,2,0]="攻+2特攻+2速+2"
//     同构——kStatMap 语义序→引擎槽）；
//   - 死亡事件先匹配施放者，成功后只为己方下一次登场挂接棒。
//   - 实例：黑死魔能 36577 [1319]|[2,2,0,0,0,0]（特攻140 纯链）。
//
// 动工前置三查（2026-10-03）：①内核 grep 1424/1319 无硬编码 ②effect_meta 无分类牵连
//   ③moves_lib 全 worktree 并集无注册——真缺口。切片：side_effect 表 arg_count
//   1424=2/1319=6 与 effect_info.args_num 一致；31 载体切片自洽（1319 尾位载体六槽
//   向量与 4399 文本逐一吻合）。
//
// 先例：J14 1274（翻倍判据/审计槽）、K3 330（k_thorn_reflect.cpp 死亡继承两段
//   watcher）、J48（kStatMap）。
// 场景回归：test/scenario/scenario_1700_death_relay_chance.cpp（1700 号段）。

#include "common.h"
#include "limited_skill.h"

#include <abnormal-system/abnormal-types.h>

#include <algorithm>

namespace {

// 语义序（攻,防,特攻,特防,速,命中）→ 引擎能力槽（J48 同表）。
constexpr int kStatMap[6] = {0, 2, 1, 3, 4, 5};

constexpr int kAudit1424Base = 990142400;   // +owner：1424 有效概率审计槽

// 自身任一正槽（J14/J76 助手同判据；匿名空间不跨 TU，就地重写）。
bool j81_has_any_stat_up(const BattleContext* ctx, int side) {
    for (int i = 0; i < BattleContext::kAbilityLevelSlotCount; ++i) {
        if (ctx->ability_levels[side][i] > 0) {
            return true;
        }
    }
    return false;
}

}  // namespace

// ── 1424 —— {0}%令对手{1}，自身处于能力提升状态时概率翻倍 ──
// int_args = [owner, target, chance, anomaly]（args_num=2）。
EffectResult effect_1424_chance_double_on_boosts(BattleContext* ctx, const EffectArgs& args) {
    EFFECT_ARG_GUARD(ctx != nullptr, 1424, args, "需要 ctx");
    EFFECT_ARG_GUARD(args.int_args != nullptr && args.int_count >= 4, 1424, args,
                     "1424 布局=[owner,target,概率,异常]");
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int chance = args.int_args[2];
    EFFECT_ARG_GUARD(owner >= 0 && owner <= 1 && target >= 0 && target <= 1, 1424, args,
                     "需要 owner/target ∈ {0,1}");
    EFFECT_ARG_GUARD(is_valid_abnormal_status_id(args.int_args[3]), 1424, args,
                     "{1} 须为合法异常码");
    EFFECT_ARG_GUARD(chance > 0, 1424, args, "需要 概率 > 0");
    // 翻倍门槛在掷点前求值（自身任一正槽）；封顶 100。审计槽供场景无随机断言。
    const int eff = j81_has_any_stat_up(ctx, owner) ? std::min(2 * chance, 100) : chance;
    ctx->plugin_storage[kAudit1424Base + owner] = eff;
    if (g_core && g_core->apply_anomaly_checked) {
        (void)g_core->apply_anomaly_checked(ctx, target, args.int_args[3],
                                            random_anomaly_duration(), owner, eff,
                                            ChanceSource::Skill);
    }
    return EffectResult::kOk;
}

// ── 1319 —— 自身下次被击败后下一只出场的精灵{0}（语义序六槽向量）──
// int_args = [owner, target, 六槽×6]（args_num=6）。
EffectResult effect_1319_defeat_relay_sixslot(BattleContext* ctx, const EffectArgs& args) {
    EFFECT_ARG_GUARD(ctx != nullptr, 1319, args, "需要 ctx");
    EFFECT_ARG_GUARD(args.int_args != nullptr && args.int_count >= 8, 1319, args,
                     "1319 布局=[owner,target,六槽×6]");
    const int owner = args.int_args[0];
    EFFECT_ARG_GUARD(owner >= 0 && owner <= 1, 1319, args, "owner 越界");
    if (!g_core || !g_core->stat_change) {
        return EffectResult::kOk;
    }
    // once 在过滤前就会消耗，不能被对方阵亡抢走。换下后也不能借队友阵亡接棒。
    const int slot = ctx->on_stage[owner];
    const std::vector<int> vec(args.int_args + 2, args.int_args + 8);
    limited_skill::watch(ctx, owner, 1319, EventType::EVENT_DEATH, WatcherScope::ON_STAGE, 0,
        [owner, slot, vec](BattleContext* c, const BattleEvent& ev) {
            if (ev.target != owner || ev.slot != slot) return false;
            limited_skill::watch(c, owner, 1319, EventType::EVENT_ENTER_STAGE, WatcherScope::TEAM, 0,
                [owner, vec](BattleContext* b, const BattleEvent& entry) {
                    if (entry.actor != owner) return false;
                    for (int i = 0; i < 6; ++i)
                        if (vec[i]) g_core->stat_change(b, owner, kStatMap[i], vec[i]);
                    return true;
                });
            return true;
        });
    return EffectResult::kOk;
}

SKILL_EFFECT(1424, effect_1424_chance_double_on_boosts)
SKILL_EFFECT(1319, effect_1319_defeat_relay_sixslot)
