// 圣光莫妮卡（神谕 3711）魂印 2492 —— 宁界之律 / 琼华之庇 / 最优系别（精灵王线 2026-09-24）
//
// 官方全文（effect_icon 2072 / effect 2492，**boss 有效**）：
//   出战时，自身获得4道宁界之律，然后自身消耗对应位置技能的全部PP值并恢复己方上只在场
//   精灵PP值为0的技能全部PP值，触发成功则为其附加1道琼华之庇
//   | 自身拥有宁界之律时，选择使用技能不受PP值限制 且回合结束时，若对手当回合未选择技能
//   则消耗1层并令对手沉默2回合，未触发则2回合内自身将对手、对方上只在场精灵的最优系别
//   作为对手系别计算克制系数，自身宁界之律层数达到5时前述所有回合数+1 |（boss无效→此处 boss 有效）
//
// 触发成功口径（语料 idx=94 + 用户补充）：上只在场精灵存在且存活，且其有 pp==0 的技能位
// 可恢复；"0/0 技能"（无限 PP，maxPP<=0）不算可恢复——**第五位（槽 4）0/0 永远算成功**。
// 无论恢复几个技能，琼华之庇只 +1。琼华之庇按被加庇精灵槽位记层数（0..4）：换下保留、
// 阵亡/消逝清除。对手来源清 PP 每道保留 1 点，每个空槽独立提供攻守修正。
// 最优系别（effect_des 489）= 伤害 snapshot 处在给定系别及其子系别里取：攻击取最高，
// 受击取最低，双方都有时按当前系别。battleFsm 消费 ws.optimal_elem_rounds（1 只管攻击，2 攻守都管）。
#include "common.h"
#include "../monika_runtime.h"

namespace {

constexpr int kMark = 2492;

inline bool onstage_2492(BattleContext* ctx, int owner) {
    return ctx->on_stage[owner] >= 0 && ctx->on_stage[owner] < 6
        && ctx->getPet(owner).soulMark.id == kMark;
}

bool selected_skill_is_attack(BattleContext* ctx, int side) {
    if (!ctx || side < 0 || side > 1 || ctx->roundChoice[side][0] != 1) {
        return false;
    }
    const int idx = ctx->roundChoice[side][1];
    if (idx < 0 || idx >= static_cast<int>(ctx->getPet(side).skills.size())) {
        return false;
    }
    return ctx->getPet(side).skills[static_cast<std::size_t>(idx)].type
        != SkillType::Attribute;
}

// 出场 PP 转移链：成功返回 true 并给上只 ally +1 庇（绑定被恢复者）。
bool pp_transfer_chain(BattleContext* ctx, int owner) {
    const int prev_slot = ctx->prev_on_stage_slot[owner];
    if (prev_slot < 0 || prev_slot > 5) {
        return false;   // 不存在上只（首发）
    }
    ElfPet& ally = ctx->seerRobot[owner].elfPets[prev_slot];
    if (ally.hp <= 0) {
        return false;   // 上只死亡
    }
    bool any_qualifying = false;
    for (int i = 0; i < 5; ++i) {
        const bool qualifying = ally.skills[i].id > 0 && ally.skills[i].pp == 0
            && (i == 4 || ally.skills[i].maxPP > 0);   // 0/0 不算；第五位 0/0 永远算
        if (!qualifying) {
            continue;
        }
        any_qualifying = true;
        // 自身消耗对应位置技能的全部 PP（有多少耗多少；无限 PP 槽不动）
        ElfPet& me = ctx->getPet(owner);
        if (me.skills[i].pp > 0) {
            me.skills[i].pp = 0;
        }
        if (g_core && g_core->pp_restore_slot) {
            g_core->pp_restore_slot(ctx, owner, prev_slot, i);
        }
    }
    if (!any_qualifying) {
        return false;
    }
    moni_bi_add(ctx, owner, prev_slot, 1);
    return true;
}

// TEAM 级回合开始 tick（passive_effects，不随莫妮卡上下场失效）：
// ① 琼华之庇触发后，对手直到下回合结束先制失效落地；
// ② 5 道宁界之律：最优系别视图常驻。
EffectResult monika_team_round_start(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 1) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    const int opp = 1 - owner;
    if (moni_pub_get(ctx->plugin_storage, kMoniPubLv + owner) == 5) {
        ctx->ws.optimal_elem_rounds[owner] = 2;
    }
    const int until = moni_pub_get(ctx->plugin_storage, kMoniBiPrioUntilBase + opp);
    if (until > 0 && ctx->roundCount <= until) {
        ctx->ws.priority_nullified[opp] = true;
    }
    return EffectResult::kOk;
}

// 487 是印记，按 313 不能被当作一回合盔消除。为下一次攻击提供一次可穿判定，
// 同源重授时覆盖旧的判定。鸾歌余音可能先消耗一半律，故在命中时才取概率。
void arm_law_guard(BattleContext* ctx, int owner) {
    if (moni_pub_get(ctx->plugin_storage, kMoniPubLv + owner) <= 0) return;
    ctx->rule_center_.grant_seal(
        owner, ctx->on_stage[owner], kMark, 1 - owner, SealKind::SEAL_ATTACK, 1, 0, true,
        EffectScope::ON_STAGE,
        [owner](BattleContext* c, int user, int, bool) {
            if (!c->ws.nonnative_immune_armed[owner]) return false;
            const int n = moni_pub_get(c->plugin_storage, kMoniPubLv + owner);
            return n > 0 && roll_soul_gate(*c, kMark, 1, owner, user, std::min(25 * n, 100),
                                           100, ChanceSingleton::SkipDraw);
        });
}

void install_monika_bindings(BattleContext* ctx, int owner) {
    if (!ctx || owner < 0 || owner > 1) {
        return;
    }
    if (ctx->plugin_storage.count(kMoniInstallBase + owner)) {
        return;
    }
    ctx->plugin_storage[kMoniInstallBase + owner] = 1;
    // 使用事件在判定后才投递。若同轮还有额外行动，按当时的律重新判定。
    ctx->event_center_.register_watcher(
        EventType::EVENT_SKILL_USED, owner, ctx->roundCount, 0, false,
        [owner](BattleContext* c, const BattleEvent& ev) {
            if (ev.actor == 1 - owner && !ev.used_attribute && onstage_2492(c, owner))
                arm_law_guard(c, owner);
        }, WatcherScope::TEAM, 0, 0, BattleCallbackCopy::Audited);
    // 琼华之庇：持有方（本 side）在场精灵 PP 被清（blocked=true）→ 对手直到下回合结束先制失效。
    ctx->event_center_.register_watcher(
        EventType::EVENT_PP_REDUCED, owner, ctx->roundCount, 0, /*once=*/false,
        [owner](BattleContext* wctx, const BattleEvent& ev) {
            if (!wctx || !ev.blocked || ev.target != owner) {
                return;
            }
            if (ev.actor != 1 - owner) {
                return;
            }
            const int opp = 1 - owner;
            wctx->ws.priority_nullified[opp] = true;
            moni_pub_set(wctx->plugin_storage, kMoniBiPrioUntilBase + opp,
                         wctx->roundCount + 1);
        },
        WatcherScope::TEAM, ctx->watcher_valid_id[owner], 0, BattleCallbackCopy::Audited);
    for (EventType event : {EventType::EVENT_DEATH, EventType::EVENT_VANISH}) {
        ctx->event_center_.register_watcher(
            event, owner, ctx->roundCount, 0, false,
            [owner](BattleContext* c, const BattleEvent& ev) {
                if (ev.target != owner || ev.slot < 0 || ev.slot >= 6) return;
                moni_bi_clear(c, owner, ev.slot);
                if (c->seerRobot[owner].elfPets[ev.slot].soulMark.id == kMark) {
                    moni_set_law(c, owner, 0);
                }
            }, WatcherScope::TEAM, ctx->watcher_valid_id[owner], 0, BattleCallbackCopy::Audited);
    }
    // 488 两项都写了「额外」。逐击读取持有者的当前 PP，避免使用技能后跨回合滞后。
    for (bool attack : {true, false}) {
        ctx->register_default_damage_effect(
            DamagePhase::AMP_EXTRA, owner,
            attack ? DamageEffectCategory::AMP : DamageEffectCategory::MITIGATE,
            [attack](BattleContext* c, int side) {
                auto& d = c->resolvedDamage;
                if (!d.isRed || d.final <= 0 || (attack ? d.attackerId : d.defenderId) != side
                    || !moni_bi_active_layers(c, side)) return;
                int empty = 0;
                for (const auto& skill : c->getPet(side).skills) empty += skill.id > 0 && skill.pp == 0;
                const int percent = 100 + (attack ? 8 : -4) * empty;
                d.final = static_cast<int>(static_cast<long long>(d.final) * percent / 100);
            }, BattleCallbackCopy::Audited);
    }
    // TEAM 级永久 ROUND_START tick。
    Effect e(249206, 0, owner, /*left_round=*/0,
             EffectArgs(std::vector<int>{owner}), &monika_team_round_start);
    auto ce = std::make_unique<ContinuousEffect>(e, State::BATTLE_ROUND_START, owner,
                                                 /*duration=*/-1, ctx->roundCount);
    ce->source_id_ = kMark;
    ce->scope_ = EffectScope::TEAM;
    ctx->passive_effects.register_effect(State::BATTLE_ROUND_START, owner, std::move(ce),
                                         ctx->round_effect_valid_id[owner]);
}

// 登场（战斗开始 + 每次切换上场）：钩子由 activate_soul_mark 显式调用——
// 中场 CHOOSE_PET 换宠也保证触发（OPERATION_ENTER_EXIT_STAGE 节点在换宠路径不跑）。
void monika_on_enter(BattleContext* ctx, int owner) {
    if (!ctx || owner < 0 || owner > 1) {
        return;
    }
    // 钩子对替补位激活也会跑（activate 扫 6 槽），且每回合更新器会重复触发——
    // ① 只有"被激活的那只当前在场"才看出战链；② 每次上场（on_stage_storage 生命周期）
    // 只执行一次：换宠下场清槽 → 再上场重新看出战链，正合"出战时"语义。
    if (!onstage_2492(ctx, owner)) {
        return;
    }
    install_monika_bindings(ctx, owner);
    auto& oss = ctx->getPet(owner).on_stage_storage;
    if (oss.count(kMark)) {
        return;
    }
    oss[kMark] = true;
    // 出战律 = max(当前, 4)：4 为重置值，已到 5 则保留 5（用户口径，max 函数）
    const int cur = moni_pub_get(ctx->plugin_storage, kMoniPubLv + owner);
    moni_set_law(ctx, owner, std::max(cur, 4));
    pp_transfer_chain(ctx, owner);
    moni_bi_clear_dead(ctx, owner);
    moni_bi_sync_pub(ctx, owner);
}

EffectResult monika_round_start(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1 || !onstage_2492(ctx, owner)) {
        return EffectResult::kOk;
    }
    const int lv = moni_pub_get(ctx->plugin_storage, kMoniPubLv + owner);
    // 有律 → 选技能不受 PP 限制（ctx 级信号，无为觉者 2260 同款）
    ctx->ignore_pp[owner] = lv > 0;
    arm_law_guard(ctx, owner);
    // 概率免控（用户 2026-09-25 口径）：每层 25% 免疫每次**现代**异常施加。
    // 回合窗口票（ROUND_START 重授，固定句柄刷新）；掷骰在 condition 里现场读律层数
    // （施加时点为准，回合中途耗律立即降概率）；主动毒走古早层（apply_anomaly_ancient
    // 只查 Ancient）天然不受影响——"挡不住主动毒"口径。
    if (lv > 0) {
        ctx->grant_immunity(owner, ImmunityType::ANOMALY, coverage_all(),
                            /*anomaly_mask=*/0, /*duration_rounds=*/1, /*source_id=*/2492100,
                            /*soul_immunity=*/false, EffectScope::ON_STAGE,
                            /*counts=*/0, /*source_effect_id=*/2492, ImmunityTier::Modern,
                            /*condition=*/nullptr, [owner](BattleContext* c, int) {
                                const int n =
                                    moni_pub_get(c->plugin_storage, kMoniPubLv + owner);
                                return n > 0 && roll_soul_gate(*c, kMark, 0, owner, owner, 25 * n, 100);
                            });
    }
    // 最优系别视图按到期回合重写 ws（ws 每回合 reset）
    if (const int until = moni_pub_get(ctx->plugin_storage, kMoniPubOptUntil + owner);
        until > 0 && ctx->roundCount <= until && ctx->ws.optimal_elem_rounds[owner] == 0) {
        ctx->ws.optimal_elem_rounds[owner] = 1;
    }
    // ② 每有 1 道宁界之律，自身受到的攻击伤害减少 8%（宁界之律是莫妮卡自身资源，
    //    只在莫妮卡在场时生效；ws 每回合 reset → 此处重写）。
    if (lv > 0) {
        int(&slots)[4] = ctx->ws.damage_reduce_add[owner];
        for (int i = 0; i < 4; ++i) {
            if (slots[i] == 0) {
                slots[i] = 8 * lv;
                break;
            }
        }
    }
    return EffectResult::kOk;
}

// ① 每有 1 道宁界之律，自身使用的攻击技能先制 +1（先手权结算时点）。
EffectResult monika_move_right(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1 || !onstage_2492(ctx, owner)) {
        return EffectResult::kOk;
    }
    const int lv = moni_pub_get(ctx->plugin_storage, kMoniPubLv + owner);
    if (lv > 0 && selected_skill_is_attack(ctx, owner)) {
        ctx->ws.preemptive_level[owner] += lv;
    }
    return EffectResult::kOk;
}

EffectResult monika_phase_end(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1 || !onstage_2492(ctx, owner)) {
        return EffectResult::kOk;
    }
    const int lv = moni_pub_get(ctx->plugin_storage, kMoniPubLv + owner);
    if (lv <= 0) {
        return EffectResult::kOk;
    }
    const int opp = 1 - owner;
    const bool selected = ctx->roundChoice[opp][0] == 1 /*SELECT_SKILL*/;
    const int extra = (lv >= 5) ? 1 : 0;   // 满 5 层：前述所有回合数 +1
    if (!selected) {
        // 未选择技能：耗 1 律 + 沉默（**5 律不消耗**，用户口径）
        if (lv < 5) {
            moni_set_law(ctx, owner, lv - 1);
        }
        if (ctx->getPet(opp).hp > 0 && g_core && g_core->apply_anomaly) {
            const auto result = g_core->apply_anomaly(
                ctx, opp, static_cast<int>(AbnormalStatusId::Silence), 2 + extra, owner);
            //
            //
            if (result != ApplyAnomalyResult::SUCCESS &&
                result != ApplyAnomalyResult::REPLACED_EXISTING &&
                result != ApplyAnomalyResult::DURATION_EXTENDED &&
                result != ApplyAnomalyResult::CONVERTED) {
                moni_pub_set(ctx->plugin_storage, kMoniPubOptUntil + owner,
                             ctx->roundCount + 1 + extra);
            }
        }
    }
    return EffectResult::kOk;
}

}  // namespace

SOUL_PROGRAM(2492, {SoulMarkNodeRef(State::BATTLE_ROUND_START, &monika_round_start),
                    SoulMarkNodeRef(State::BATTLE_FIRST_MOVE_RIGHT, &monika_move_right),
                    SoulMarkNodeRef(State::BATTLE_OLD_ROUND_END_1, &monika_phase_end)});
SOUL_MARK_HOOKS(2492, &monika_on_enter, nullptr);
