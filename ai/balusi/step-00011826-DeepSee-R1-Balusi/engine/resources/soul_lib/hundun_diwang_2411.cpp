// 混沌地王莱茵哈特（神谕 3516）魂印 —— 封邪之嶂 / 留魂之蛊（精灵王线批 A，2026-09-24）
//
// 官方全文（effect_icon 1985 / effect 2411，args「1 0」）：
//   ① 自身护盾被击破时，附加对手最大体力1/3的百分比伤害且下次受到攻击的伤害额外减少50%；
//   ② 自身能力提升被消除、吸取时，自身获得1层封邪之嶂与400点护盾；
//   ③ 自身每次受到高于自身最大体力1/3的固定伤害、百分比伤害后，恢复等同于护盾值的体力；
//   ④ 回合开始时，若自身处于能力提升状态则为自身附加400点护盾，若自身不处于能力提升状态
//      则当回合战斗阶段结束时吸取对手最大体力的1/3并获得等量护盾，最高叠加至400点；
//   ⑤ 战斗阶段结束时，若自身的护盾值为400的正整数倍则为对手种下1只留魂之蛊；
//   （boss无效）
//
// 解析 idx=190：回血落地后插入真伤，减疗至零不触发。DES 469、470 规定受益者与持有者。
#include "common.h"
#include "../absorb.h"
#include "../diwang_runtime.h"

namespace {

constexpr int kMark = 2411;

inline bool is_diwang_onstage(BattleContext* ctx, int owner) {
    return ctx->on_stage[owner] >= 0 && ctx->on_stage[owner] < 6
        && ctx->getPet(owner).soulMark.id == kMark;
}

// ── 嶂层数（per-pet 下场保留；发布槽同步给技能侧/承伤乘区）──
inline int zhang_layers(BattleContext* ctx, int owner) {
    return diwang_pub_get(ctx->plugin_storage, kDiwangPubZhang + owner);
}

// 124816_06 T21–27 / 185700_08 T32：三笔魂印盾各自封顶，技能盾另计。
constexpr int kBoostShield = kMark * 100 + 94;
constexpr int kRemovedShield = kMark * 100 + 95;
void replenish(ElfPet& p, int source, int gain = kDiwangShieldUnit) {
    auto& bank = p.shield_bank_;
    const int old = bank.quantity_of(source);
    if (old > 0) bank.refresh_source(source, std::min(kDiwangShieldUnit, old + gain));
    else bank.add(ShieldBank::kSoulShieldPriority, std::min(kDiwangShieldUnit, gain), source, 0);
}
constexpr int kNextAttack = kMark * 100 + 92;
constexpr int kDeathPending = kMark * 100 + 93;

// DES 466：命中的攻击技能在行动后检查，包括完全被盾挡住的攻击。
EffectResult after_attack(BattleContext* ctx, const EffectArgs& args) {
    const int owner = resolve_owner_from_args(ctx, args);
    const int foe = 1 - owner;
    if (!is_diwang_onstage(ctx, owner) || zhang_layers(ctx, owner) <= 0
        || ctx->ws.skill_exec_result[foe] != SkillExecResult::HIT) return EffectResult::kOk;
    const int idx = ctx->executing_skill_slot(foe);
    auto& other = ctx->getPet(foe);
    if (idx < 0 || idx >= 5 || other.skills[idx].type == SkillType::Attribute) return EffectResult::kOk;
    if (other.shield_bank_.total() > ctx->getPet(owner).shield_bank_.total())
        other.shield_bank_.clear(); // 消除非击破
    return EffectResult::kOk;
}

void refresh_allies(BattleContext* ctx, int owner) {
    const int holder = ctx->find_pet_with_soulmark(owner, kMark);
    ctx->ws.shield_absorb_bonus_pct[owner] = holder >= 0 && holder != ctx->on_stage[owner]
        ? 10 * zhang_layers(ctx, owner) : 0;
}

// ═══ 登场：挂全部 watcher + 兜底重写承伤乘区 ═══
EffectResult diwang_on_enter(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    auto& storage = ctx->getPet(owner).soulmark_storage;
    constexpr int kSlotKey = kMark * 100 + 91;
    if (storage.count(kSlotKey)) {
        return EffectResult::kOk;   // watcher 一次挂永久（TEAM）
    }
    storage[kSlotKey] = true;

    // 每次受攻伤独立消耗，先于护盾吸收。因此本次破盾只会影响后续攻击。
    ctx->register_default_damage_effect(
        DamagePhase::REDUCE_PCT, owner, DamageEffectCategory::MITIGATE,
        [](BattleContext* c, int side) {
            auto& d = c->resolvedDamage;
            if (d.defenderId != side || !d.isRed || d.isDirect || d.final <= 0
                || !is_diwang_onstage(c, side)) return;
            if (c->getPet(side).on_stage_storage.erase(kNextAttack)) d.reduce_extra(50);
        }, BattleCallbackCopy::Audited);

    for (State st : {State::BATTLE_FIRST_AFTER_ACTION, State::BATTLE_SECOND_AFTER_ACTION}) {
        Effect wrapper(kMark * 100 + 90, 0, 1 - owner, -1,
                       EffectArgs(std::vector<int>{owner, 1 - owner}), &after_attack);
        auto ce = std::make_unique<ContinuousEffect>(wrapper, st, 1 - owner, -1, ctx->roundCount);
        ce->source_id_ = kMark;
        ce->scope_ = EffectScope::TEAM;
        ctx->register_soulmark_effect(st, 1 - owner, std::move(ce));
    }

    ctx->event_center_.register_watcher(
        EventType::EVENT_ENTER_STAGE, owner, ctx->roundCount, 0, false,
        [owner](BattleContext* c, const BattleEvent& ev) {
            if (ev.actor == owner) refresh_allies(c, owner);
        }, WatcherScope::TEAM);
    ctx->event_center_.register_watcher(
        EventType::EVENT_TAKE_DAMAGE, owner, ctx->roundCount, 0, false,
        [owner](BattleContext* c, const BattleEvent& ev) {
            if (ev.target != owner || ev.actor != 1 - owner
                || ev.damage_kind != static_cast<int>(DamageKind::NORMAL)
                || !c->ws.ignore_shield[ev.actor] || !c->ws.shield_absorb_bonus_pct[owner]) return;
            const auto& pet = c->getPet(owner);
            // DES 469、S6-2：逐层累计倍率，最后一次取整。
            const int restore = pet.shield_bank_.total() * 40 * zhang_layers(c, owner) / 100;
            if (pet.hp > 0 && restore > 0) g_core->heal_amount(c, owner, restore);
        }, WatcherScope::TEAM);

    // ① 破盾：对手 max/3 百分比伤害 + 下次受攻伤减 50%（pending 旗）。
    ctx->event_center_.register_watcher(
        EventType::EVENT_SHIELD_BROKEN, owner, ctx->roundCount, 0, /*once=*/false,
        [owner](BattleContext* wctx, const BattleEvent& ev) {
            if (!wctx || ev.target != owner || !is_diwang_onstage(wctx, owner)) {
                return;
            }
            if (ev.damage_kind == static_cast<int>(DamageKind::FIXED)
                || ev.damage_kind == static_cast<int>(DamageKind::PERCENT_VALUE)) return;
            // 混沌地王篇 S1-1：总盾归零才反伤并登记下次减伤。
            // 多来源护盾可能只耗尽其中一笔，炸掉全部护盾仍可触发。
            if (wctx->getPet(owner).shield_bank_.total() > 0) return;
            if (g_core && g_core->deal_pink_damage) {
                const int max_hp = resolve_pet_max_hp(wctx->getPet(1 - owner));
                g_core->deal_pink_damage(wctx, 1 - owner, max_hp / 3,
                                         DamageKind::PERCENT_VALUE, owner);
            }
            wctx->getPet(owner).on_stage_storage[kNextAttack] = true;
        },
        WatcherScope::TEAM);

    // ② 强化被消除/吸取（K4 事件）：+1 嶂 + 400 盾。在场守卫（用户口径）。
    ctx->event_center_.register_watcher(
        EventType::EVENT_STAT_BOOSTS_LOST, owner, ctx->roundCount, 0, /*once=*/false,
        [owner](BattleContext* wctx, const BattleEvent& ev) {
            if (!wctx || ev.target != owner || !is_diwang_onstage(wctx, owner)) {
                return;
            }
            diwang_add_zhang(wctx, owner);
            replenish(wctx->getPet(owner), kRemovedShield);
        },
        WatcherScope::TEAM);

    // ③ 受高粉：恢复等同于护盾值的体力（0 血不触发；插入结算=事件 drain 里回血）。
    ctx->event_center_.register_watcher(
        EventType::EVENT_TAKE_PINK_DAMAGE, owner, ctx->roundCount, 0, /*once=*/false,
        [owner](BattleContext* wctx, const BattleEvent& ev) {
            if (!wctx || ev.target != owner || !is_diwang_onstage(wctx, owner)) {
                return;
            }
            ElfPet& me = wctx->getPet(owner);
            if (me.hp <= 0) {
                return;   // 默认 0 血不触发
            }
            const int threshold = resolve_pet_max_hp(me) / 3;
            if (ev.amount <= threshold) {
                return;
            }
            const int shield = me.shield_bank_.total();
            if (shield > 0 && g_core && g_core->heal_amount) {
                g_core->heal_amount(wctx, owner, shield);
            }
        },
        WatcherScope::TEAM);

    // DES 470。先记当轮次数再回血，双方同时持蛊时也不会递归重复触发。
    const int holder = ctx->on_stage[owner];
    // 满血时执行回复也算一次（200545_01 T17、T27：1140/1140 用天造草昧仍扣 40）。
    for (const EventType type : {EventType::EVENT_HEAL_RESTORED, EventType::EVENT_HEAL_AT_FULL}) ctx->event_center_.register_watcher(
        type, owner, ctx->roundCount, 0, false,
        [owner, holder](BattleContext* c, const BattleEvent& ev) {
            const int opp = 1 - owner;
            if (ev.target != opp || ev.amount <= 0) return;
            const int count = diwang_gu_count(c, opp);
            if (count <= 0) return;
            const int slot = c->on_stage[opp];
            const int stamp = diwang_gu_key(kDiwangGuRound, opp, slot);
            const int cap = diwang_gu_key(kDiwangPubGuCap, opp, slot);
            auto& store = c->plugin_storage;
            const int used = diwang_pub_get(store, stamp) == c->roundCount ? diwang_pub_get(store, cap) : 0;
            if (used >= count) return;
            diwang_pub_set(store, stamp, c->roundCount);
            // 212122_20 T16–20：每次回血只用一只，其余留待下一次。
            diwang_pub_set(store, cap, used + 1);
            auto& carrier = c->getPet(opp);
            const bool present = c->on_stage[owner] == holder && is_diwang_onstage(c, owner)
                              && c->getPet(owner).hp > 0;
            // 场下的蛊不把击杀记给此时在场的队友。
            if (present) absorb_hp::take(c, owner, opp, kDiwangGuHealDmg, DamageKind::TRUE_DMG);
            else if (carrier.hp > 0) g_core->deal_true_damage(c, opp, kDiwangGuHealDmg, -1);
        }, WatcherScope::TEAM);
    ctx->event_center_.register_watcher(
        EventType::EVENT_DEATH, owner, ctx->roundCount, 0, false,
        [owner, holder](BattleContext* c, const BattleEvent& ev) {
            if (ev.target != owner || ev.slot != holder) return;
            c->seerRobot[owner].elfPets[holder].soulmark_storage[kDeathPending] = true;
        }, WatcherScope::TEAM);
    return EffectResult::kOk;
}

// DES 326、470：被击败时再减只数。同一死亡判定内的恢复先响应蛊（语料 idx=190）。
EffectResult diwang_defeated(BattleContext* ctx, const EffectArgs& args) {
    const int owner = resolve_owner_from_args(ctx, args);
    const int holder = resolve_subject_slot_from_args(args);
    if (holder < 0 || !ctx->seerRobot[owner].elfPets[holder].soulmark_storage.erase(kDeathPending))
        return EffectResult::kOk;
    for (int slot = 0; slot < 6; ++slot) {
        const int key = diwang_gu_key(kDiwangPubGu, 1 - owner, slot);
        const int n = diwang_pub_get(ctx->plugin_storage, key);
        if (n > 0) diwang_pub_set(ctx->plugin_storage, key, n - 1);
    }
    return EffectResult::kOk;
}

// ═══ 回合开始：有提升 → +400 盾；无提升 → 授旗（阶段末吸取分支）═══
EffectResult diwang_round_start(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    refresh_allies(ctx, owner);
    ElfPet& me = ctx->getPet(owner);
    if (me.soulMark.id != kMark) {
        return EffectResult::kOk;
    }
    bool boosted = false;
    for (int i = 0; i < BattleContext::kAbilityLevelSlotCount; ++i) {
        if (ctx->ability_levels[owner][i] > 0) {
            boosted = true;
            break;
        }
    }
    if (boosted) {
        replenish(me, kBoostShield);
    }
    ctx->ws.diwang_phase_drain_arm[owner] = !boosted;
    return EffectResult::kOk;
}

// ═══ 战斗阶段结束：无提升分支吸取；盾值 = 400 正整数倍 → 种 1 蛊 ═══
EffectResult diwang_phase_end(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    ElfPet& me = ctx->getPet(owner);
    if (me.soulMark.id != kMark) {
        return EffectResult::kOk;
    }
    if (ctx->ws.diwang_phase_drain_arm[owner] && g_core && g_core->deal_pink_damage && g_core->heal_amount) {
        // 212200_11 T4：1196 最大体力、35% 百抗，扣 259，盾仍给 398。
        const int amount = resolve_pet_max_hp(ctx->getPet(1 - owner)) / 3;
        absorb_hp::take(ctx, owner, 1 - owner, amount, DamageKind::PERCENT_VALUE);
        if (amount > 0) replenish(me, kMark, amount);
    }
    ctx->ws.diwang_phase_drain_arm[owner] = false;
    // ⑤ 盾值 = 400 的正整数倍 → 种 1 只蛊
    const int total = me.shield_bank_.total();
    if (total > 0 && total % kDiwangShieldUnit == 0) {
        diwang_plant_gu(ctx, 1 - owner, 1);
    }
    return EffectResult::kOk;
}

}  // namespace

SOUL_PROGRAM(2411, {SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, &diwang_on_enter,
                     /*once=*/false, /*early=*/true),
                    SoulMarkNodeRef(State::BATTLE_ROUND_START, &diwang_round_start,
                     false, false, SoulScope::ROSTER),
                    SoulMarkNodeRef(State::BATTLE_ROUND_END, &diwang_phase_end),
                    SoulMarkNodeRef(State::BATTLE_DEFEAT_STATUS, &diwang_defeated,
                     false, false, SoulScope::ROSTER)});
