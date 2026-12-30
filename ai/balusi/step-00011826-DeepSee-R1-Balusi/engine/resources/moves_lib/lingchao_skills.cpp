// 灵巢之主·索杰德尔 4599 技能组（2026-09-20）
//
// 官方技能全文 = reference/scrape_4399/out/pets_full.jsonl（灵巢之主·索杰德尔节）；
// 效果模板 = DB effect_info。命起/魂落层数走共享层 effects/lingchao_layers.h（与魂印侧同源）。
//
// 已实现：
//   37083 迴还（先三 90 必中）：1164 反转对手提升，未满足/失败则消除提升+回合类 /
//        1056(已有) 反转自身下降→成功则2回合对手属性技无效 / 1686 先手增伤(对手体力高额外)
//   37084 碎魂之爪（120）：1581 对手体力低于1/2 → 伤害 +200%
//   37085 凝魂之息（130）：452 3回合内所有攻击伤害为自己回血
//   37089 蒙尘古音（80）：933 未击败则己方下2次攻击必暴
//   28582 千魂之结：712 3回合内将对手攻/特攻能力置零
//   28583 命诞如虚：2106 命起+1（镜像魂落）+ 命起高于魂落时回血并附加等量百分比
//   28584 魂殒若梦：2107 魂落+1（镜像命起）+ 魂落高于命起时消逝对手场下阵亡精灵
//   37087 无念归空净（150）：1952 无视对手提升→异常 / 2079 对手有护盾则先制+1并无视其护盾
//
// TODO（需新引擎能力，逐条留痕）：
//   604 黯玉咒言「威力随机50-150，连续使用每次+50，最高150」——需 per-skill 连用计数
//       （现成 9「连续使用每次威力增加{0}，最高威力{1}」可直接套用该模板，未接）；
//   571 陨灵命劫「4回合后造成500固伤，重复使用不叠加」——需延迟结算计时器；
//   1304 魂殒若梦「下N回合攻击忽略对手{1}%双防」——需伤害管线的"忽略双防%"阶段；
//   1779 命诞如虚「对手下N次切换时吸取下只出场精灵1/{1}体力」——需 EVENT_SWAP 载荷；
//   1702 命诞如虚「自身主动切换下场后令己方下只出战时恢复{0}体力」——需下场→下只登场回调。
#include "../lingchao_layers.h"

#include "common.h"
#include "limited_skill.h"
#include "official_levels.h"

namespace {

// ⚠️ 与 soul_lib/lingchao_4599.cpp 同一注册键（effect_icon.effect_id）。
//    4599 是 monster id，不能作魂印键（2026-09-27 对齐，见 include/effects/lingchao_layers.h 同款教训）。
constexpr int kLingchaoMarkId = 2193;

// ── 1164 反转对手能力提升状态，若未满足条件或反转失败则消除对手能力提升状态和回合类效果 ──
// Args=[owner,target]。走真原语：反转（查免弱 STAT_DROP）；未反转 → 消除提升（查 STAT_CLEAR）
// + 断回合。"未满足或反转失败"两条件合一：只要没真反转就执行补偿分支。
EffectResult effect_1164_reverse_or_clear(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 2) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    if (owner < 0 || owner > 1 || target < 0 || target > 1) {
        return EffectResult::kOk;
    }
    if (!g_core || !g_core->stat_boost_reversal) {
        return EffectResult::kOk;
    }
    if (g_core->stat_boost_reversal(ctx, target) == StatReversalResult::REVERSED) {
        return EffectResult::kOk;   // 反转成功 → 补偿分支不执行
    }
    if (g_core->clear_stat_boosts) {
        g_core->clear_stat_boosts(ctx, target);
    }
    if (g_core->break_round_effects) {
        g_core->break_round_effects(ctx, target);
    }
    return EffectResult::kOk;
}

// ── 1686 先出手时造成的攻击伤害提升{0}%，若对手当前体力值高于自身则伤害额外提升{1}% ──
// Args=[owner,target,pct,extra]。写 ws.damage_add_pct（攻击伤害 AMP 阶段读取）。
EffectResult effect_1686_first_move_boost(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 4) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int pct = args.int_args[2];
    const int extra = args.int_args[3];
    if (owner < 0 || owner > 1 || target < 0 || target > 1) {
        return EffectResult::kOk;
    }
    if (ctx->is_second_mover(owner)) {
        return EffectResult::kOk;   // 仅先出手
    }
    int total = pct;
    if (ctx->getPet(target).hp > ctx->getPet(owner).hp) {
        total += extra;   // 对手体力更高 → 额外提升
    }
    if (total > 0) {
        ctx->ws.damage_add_pct[owner] += total;
    }
    return EffectResult::kOk;
}

// ── 1581 出手时对手体力低于最大体力的1/{0}则造成的伤害提升{1}% ──
EffectResult effect_1581_low_hp_target_boost(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int denom = args.int_args[2] > 0 ? args.int_args[2] : 2;
    const int pct = (args.int_count >= 4) ? args.int_args[3] : 200;
    if (owner < 0 || owner > 1 || target < 0 || target > 1 || pct <= 0) {
        return EffectResult::kOk;
    }
    if (ctx->getPet(target).hp * denom < max_hp_of(ctx, target)) {
        ctx->ws.damage_add_pct[owner] += pct;
    }
    return EffectResult::kOk;
}

// ── 933 未击败对手则己方下{0}次攻击技能必定打出致命一击 ──
// 词条356：次数跟随己方。暴击在命中事件之前已判定，所以在回合首次
// 命中前预置必暴，等本方实际使用攻击技能才消费，空过、换人、属性技均保留。
EffectResult effect_933_next_attacks_crit(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3) return EffectResult::kOk;
    const int owner = args.int_args[0];
    const int counts = args.int_args[2];
    if (owner < 0 || owner > 1 || counts <= 0 || ctx->getPet(1 - owner).hp <= 0) {
        return EffectResult::kOk;
    }
    const int key = 990933001 + owner;
    ctx->plugin_storage[key] = counts;
    limited_skill::watch(ctx, owner, 933, EventType::EVENT_BEFORE_SKILL_HIT, WatcherScope::TEAM, 0,
        [owner](BattleContext* c, const BattleEvent&) {
            if (selected_skill_is_attack(c, owner)) c->ws.must_crit[owner] = true;
            return false;
        });
    limited_skill::watch(ctx, owner, 933, EventType::EVENT_SKILL_USED, WatcherScope::TEAM, 0,
        [owner, key](BattleContext* c, const BattleEvent& ev) {
            if (ev.actor != owner || ev.used_attribute) return false;
            const int left = any_int_or(c->plugin_storage[key]) - 1;
            if (left > 0) {
                c->plugin_storage[key] = left;
                return false;
            }
            c->plugin_storage.erase(key);
            limited_skill::cancel(c, owner, 933, EventType::EVENT_BEFORE_SKILL_HIT);
            return true;
        });
    return EffectResult::kOk;
}

// ── 452 {0}合内自身所有攻击造成的伤害都将为自己恢复体力 ──
// 命中通知尚无本击终伤。等攻击结算，换人、断回合和重挂交由通用窗口处理。
EffectResult effect_452_attack_lifesteal(BattleContext* ctx,const EffectArgs& args) {
    EFFECT_ARG_GUARD(args.int_count>=3 && args.int_args[2]>0,452,args,"rounds");
    int s=args.int_args[0];
    limited_skill::during(ctx,s,452,EventType::EVENT_ATTACK_RESOLVED,args.int_args[2],
        [s](BattleContext* c,const BattleEvent& e){
            const auto& d=c->resolvedDamage;
            if(e.actor==s && d.attackerId==s && d.final>0)
                g_core->heal_amount(c,s,d.final);
        });
    return EffectResult::kOk;
}

// ── 712 {0}回合内将对手的{1}能力降为0点 ──
// args_num=7，持续时间后为官方顺序的六个选择位。只消所选正等级。
EffectResult effect_712_zero_stat_tick(BattleContext* ctx,const EffectArgs& args) {
    EFFECT_ARG_GUARD(args.int_count>=9,712,args,"rounds + six flags");
    int t=args.int_args[1];
    for(int i=0;i<6;++i){
        if(!args.int_args[3+i])continue;
        int stat=official_levels::slot[i],lv=ctx->ability_level(t,stat);
        if(lv>0)g_core->stat_change(ctx,t,stat,-lv);
    }
    return EffectResult::kOk;
}

EffectResult effect_712_zero_stat(BattleContext* ctx,const EffectArgs& args) {
    EFFECT_ARG_GUARD(args.int_count>=9,712,args,"rounds + six flags");
    int owner=args.int_args[0],rounds=args.int_args[2];
    int start=ctx->round_effect_start_round(owner,rounds,EffectWindowKind::InRounds);
    if(start==ctx->roundCount)effect_712_zero_stat_tick(ctx,args);
    Effect wrapper(712,0,owner,-1,EffectArgs(std::vector<int>(args.int_args,args.int_args+9)),
                   &effect_712_zero_stat_tick);
    auto ce=std::make_unique<ContinuousEffect>(wrapper,State::BATTLE_ROUND_START,owner,rounds,start);
    ce->source_id_ = 712;
    ce->scope_ = EffectScope::ON_STAGE;
    ctx->register_skill_effect(State::BATTLE_ROUND_START, owner, std::move(ce));
    return EffectResult::kOk;
}

// ── 2106 为自身增加1层命起，然后若自身的命起高于魂落则使自身恢复最大体力的1/{0}
//    并造成等量百分比伤害 ──
// 层数走共享层（与魂印侧同源）；层和恒 4 → 命起+1 则魂落镜像 -1。
EffectResult effect_2106_add_mingqi(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int denom = args.int_args[2] > 0 ? args.int_args[2] : 1;
    if (owner < 0 || owner > 1 || target < 0 || target > 1) {
        return EffectResult::kOk;
    }
    const int self_slot = lingchao_find_slot(ctx, owner, kLingchaoMarkId);
    if (self_slot < 0) {
        return EffectResult::kOk;   // 该宠不是灵巢（技能由 DB 挂载，兜底）
    }
    const int mingqi = lingchao_layers(ctx, owner, self_slot, kLingchaoMingqiKey);
    int new_mingqi = mingqi + 1;
    if (new_mingqi > kLingchaoLayerSum) {
        new_mingqi = kLingchaoLayerSum;
    }
    lingchao_set_layers(ctx, owner, self_slot, new_mingqi, kLingchaoLayerSum - new_mingqi);

    if (new_mingqi <= kLingchaoLayerSum - new_mingqi) {
        return EffectResult::kOk;   // 命起未高于魂落 → 无收益
    }
    if (!g_core || !g_core->heal_amount || !g_core->deal_pink_damage) {
        return EffectResult::kOk;
    }
    const int amount = max_hp_of(ctx, owner) / denom;
    const int before = ctx->getPet(owner).hp;
    g_core->heal_amount(ctx, owner, amount);
    const int healed = ctx->getPet(owner).hp - before;   // 实际恢复量（吃封回血/上限）
    if (healed > 0) {
        g_core->deal_pink_damage(ctx, target, healed, DamageKind::PERCENT_VALUE, owner);
    }
    return EffectResult::kOk;
}

// ── 2107 为自身增加1层魂落，然后若自身的魂落高于命起则令对手场下全部阵亡精灵消逝，
//    对手场下没有阵亡精灵时附加{0}点轮回系伤害 ──
EffectResult effect_2107_add_hunluo(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 3) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int points = args.int_args[2] > 0 ? args.int_args[2] : 200;
    if (owner < 0 || owner > 1 || target < 0 || target > 1) {
        return EffectResult::kOk;
    }
    const int self_slot = lingchao_find_slot(ctx, owner, kLingchaoMarkId);
    if (self_slot < 0) {
        return EffectResult::kOk;
    }
    const int hunluo = lingchao_layers(ctx, owner, self_slot, kLingchaoHunluoKey);
    int new_hunluo = hunluo + 1;
    if (new_hunluo > kLingchaoLayerSum) {
        new_hunluo = kLingchaoLayerSum;
    }
    lingchao_set_layers(ctx, owner, self_slot, kLingchaoLayerSum - new_hunluo, new_hunluo);

    if (new_hunluo <= kLingchaoLayerSum - new_hunluo) {
        return EffectResult::kOk;   // 魂落未高于命起 → 无收益
    }
    if (!g_core) {
        return EffectResult::kOk;
    }
    int vanished = 0;
    if (g_core->vanish_spirit) {
        for (int slot = 0; slot < 6; ++slot) {
            if (slot == ctx->on_stage[target]) {
                continue;   // 场下限定
            }
            const ElfPet& pet = ctx->seerRobot[target].elfPets[slot];
            if (pet.hp <= 0 && !ctx->is_vanished(target, slot)
                && g_core->vanish_spirit(ctx, target, slot, owner) == VanishResult::VANISHED) {
                ++vanished;
            }
        }
    }
    if (vanished == 0 && g_core->deal_attribute_damage) {
        // 无阵亡可消逝 → 附加{0}点轮回系伤害（属性伤害：带系别、走红伤管线）。
        const int cycle_elem[2] = {224, 0};  //
        g_core->deal_attribute_damage(ctx, target, points, cycle_elem, owner);
    }
    return EffectResult::kOk;
}

// ── 1952 无视对手能力提升状态，无视成功则{0}%令对手{1} ──
// 命中时取强化，沿用 486 的单次攻击穿透视图，不能提前清掉 1164 要反转的等级。
EffectResult effect_1952_ignore_boosts(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 4 || !g_core) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int pct = args.int_args[2];
    const int anomaly = args.int_args[3];
    if (owner < 0 || owner > 1 || target < 0 || target > 1) {
        return EffectResult::kOk;
    }
    bool had_boost = false;
    for (int stat = 0; stat < BattleContext::kAbilityLevelSlotCount; ++stat) {
        if (ctx->ability_level(target, stat) > 0) {
            had_boost = true;
            break;
        }
    }
    if (!had_boost) {
        return EffectResult::kOk;   // 对手无提升 → "无视成功"不成立 → 不触发后续
    }
    ctx->ws.boost_pierced[target] = true;
    if (g_core->apply_anomaly && is_valid_abnormal_status_id(anomaly)
        && roll_skill_percent(*ctx, 1952, 0, owner, target, pct)) {
        // 命中阶段后面还有“受攻击解除睡眠”，本击附加的异常须在该处理之后落地。
        const auto phase = ctx->is_second_mover(owner) ? State::BATTLE_SECOND_SKILL_EFFECT
                                                       : State::BATTLE_FIRST_SKILL_EFFECT;
        Effect effect(1952, 0, owner, 0, EffectArgs(std::vector<int>{owner,target,anomaly}),
            [](BattleContext* c, const EffectArgs& a) {
                g_core->apply_anomaly(c, a.int_args[1], a.int_args[2], random_anomaly_duration(), a.int_args[0]);
                return EffectResult::kOk;
            });
        auto pending = std::make_unique<ContinuousEffect>(effect, phase, owner, 1, ctx->roundCount);
        pending->once_ = true;
        ctx->register_skill_effect(phase, owner, std::move(pending));
    }
    return EffectResult::kOk;
}

// ── 2079 对手处于护盾状态时先制+1并无视对手护盾效果 ──
// Args=[owner,target]。时点 = MOVE_RIGHT（先制判定）；"无视护盾"走 ws.ignore_shield。
EffectResult effect_2079_priority_vs_shield(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 2) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    if (owner < 0 || owner > 1 || target < 0 || target > 1) {
        return EffectResult::kOk;
    }
    if (ctx->getPet(target).shield_bank_.total() <= 0) {
        return EffectResult::kOk;   // 对手无护盾 → 不触发
    }
    ctx->ws.preemptive_level[owner] += 1;
    ctx->ws.ignore_shield[owner] = true;
    return EffectResult::kOk;
}

}  // namespace

// ── 效果注册（静态自注册）──────────────────────────────────────────
// ⚠️ 2079 需要 MOVE_RIGHT 时点（先制判定）——已在 skills.cpp 的 effect_register_state 补 case。

    SKILL_EFFECT(1164, effect_1164_reverse_or_clear);        // 迴还：反转或消除对手提升+回合类
    SKILL_EFFECT(1686, effect_1686_first_move_boost);        // 迴还：先手增伤（对手体力高额外）
    SKILL_EFFECT(1581, effect_1581_low_hp_target_boost);     // 碎魂之爪：对手低血增伤
    SKILL_EFFECT(452, effect_452_attack_lifesteal);          // 凝魂之息：攻击伤害回血
    SKILL_EFFECT(933, effect_933_next_attacks_crit);         // 蒙尘古音：未击败→下N次必暴
    SKILL_EFFECT(712, effect_712_zero_stat);                 // 按官方六位掩码归零
    SKILL_EFFECT(2106, effect_2106_add_mingqi);              // 命诞如虚：命起+1 联动
    SKILL_EFFECT(2107, effect_2107_add_hunluo);              // 魂殒若梦：魂落+1 联动
    SKILL_EFFECT(1952, effect_1952_ignore_boosts);           // 无念归空净：无视对手提升→异常
    SKILL_EFFECT(2079, effect_2079_priority_vs_shield);      // 无念归空净：对手有护盾→先制+1
