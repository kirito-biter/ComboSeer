#include <primitives/battle_primitives.h>
// 粉伤 · 时点族（怒涛·沧岚 2343 护盾锁粉、箫澈 2099 悲龙之鸣）
//
// （2026-09-17 从 lib_1.cpp 按家族拆分；代码零改动，行为由全量场景回归守护。）
// （2026-09-24 精灵王线：2343 补完 —— 永恒之水/蚀砚之泪体系、护盾先制、
//   战斗阶段结束分支、泪的护盾失效/无视攻击免疫。官方全文见 effect_icon
//   行 id=1932（⚠️ 行 id ≠ effect_id）：pet_id='[3740]' JSON 文本列、icon 1932
//   （高行=神谕后）→ effect_id 2343；同 pet 低行 icon 990 → effect 1316（神谕前，
//   args 丰富）。神谕开关选行见 pet_factory K1；2343 行 args 仅「1 1 1」，
//   参数以 tips 文本为准硬编码——官方数据本身不带参数。）
#include "common.h"
#include "../nutao_runtime.h"

// ── 效果显示 G4（2026-11-23）：逆涛发布槽显示身份（nutao_runtime.h 键族，+side 逐侧）
// ⚠️ 插件侧解码器（STATE_DISPLAY_FN）——std::any 跨 dylib type_info 不统一，
//    内核 generic any_cast 对插件写入值必抛（mistike_skills.cpp 同注）。
namespace {
bool nutao_decode_int(const std::any& stored, DecodedValue& out) {
    try {
        std::snprintf(out.text, sizeof(out.text), "%d", std::any_cast<int>(stored));
        return true;
    } catch (...) {
        return false;
    }
}
}  // namespace
STATE_DISPLAY_FN(4690000, "永恒之水(方0)", nutao_decode_int);
STATE_DISPLAY_FN(4690001, "永恒之水(方1)", nutao_decode_int);
STATE_DISPLAY_FN(4690100, "锁定保留道数(方0)", nutao_decode_int);
STATE_DISPLAY_FN(4690101, "锁定保留道数(方1)", nutao_decode_int);
STATE_DISPLAY_FN(4690200, "蚀砚之泪滴数(方0)", nutao_decode_int);
STATE_DISPLAY_FN(4690201, "蚀砚之泪滴数(方1)", nutao_decode_int);

namespace {

// ── 怒涛·沧岚 2343（**本轮只做粉伤相关子句**）──// 原文（effect_icon.pet_id=[3740], effect_id=2343, args「1 1 1」）：
//   「登场时获得400点护盾，**此护盾存在时自身受到的固定伤害、百分比伤害不超过此护盾的数值**，
//     之后自身处于护盾状态时所有技能先制+1且攻击技能使用时获得1道永恒之水，
//     自身不处于护盾状态时所有技能不消耗PP值且攻击后为对手附加1滴蚀砚之泪」
//   另有 永恒之水（攻击伤害+25%/道，至多8道）/ 蚀砚之泪（≥3滴护盾效果失效、≥4滴不可免疫与转化）
//
//
// ★ 这是粉伤管线 **CAP 阶段**的第一个真实生产者（"上限/锁伤"）。
// ★ 判据在回调里**实时求值**（`shield_bank_.total()` + "我还在不在场上"），不缓存数值：
//   护盾每回合刷新、蚀砚之泪≥3滴会让护盾效果失效——缓存一定会过期。
//   这与 693/525「注册一次 + 回调自判窗口」是同一套路。
// ★ 注册幂等靠 `soulmark_storage`（TEAM 槽，跨切换保留）：换宠回场不会重复注册。
constexpr int kCanglanMarkId = 2343;
constexpr int kCanglanEnterShield = 400;

// ── 2343 水泪计数（本轮补完段）──────────────────────────────────────
// 永恒之水：本次在场累计 + 8 道锁定（下场保留部分）。有效道数 = max(在场, 锁定)。
inline int nutao_effective_water(BattleContext* ctx, int side) {
    const int cur = nutao_pub_get(ctx->plugin_storage, kNutaoPubWater + side);
    const int lock = nutao_pub_get(ctx->plugin_storage, kNutaoPubWaterLock + side);
    return cur > lock ? cur : lock;
}

// 沧岚这一只被击败 → 对手全队的泪和自己的水清零（watcher 挂 EVENT_DEATH）。队友阵亡不清。
void nutao_clear_marks_on_death(BattleContext* ctx, int owner) {
    const int slot = ctx->on_stage[owner];
    ctx->event_center_.register_watcher(
        EventType::EVENT_DEATH, owner, ctx->roundCount,
        /*duration_rounds=*/0, /*once=*/false,
        [owner, slot](BattleContext* wctx, const BattleEvent& ev) {
            if (!wctx || ev.target != owner || ev.slot != slot) {
                return;
            }
            for (ElfPet& foe : wctx->seerRobot[1 - owner].elfPets) {
                if (foe.soulmark_storage.erase(kNutaoPubTears + owner))
                    sync_eternal_tear_suppress_mask(foe);  // 保留其他来源的抑制和旧印记
            }
            nutao_pub_set(wctx->plugin_storage, kNutaoPubWater + owner, 0);
            nutao_pub_set(wctx->plugin_storage, kNutaoPubWaterLock + owner, 0);
        },
        WatcherScope::TEAM);
}

// 行动后扣 PP 前没有插件时点：命中走 ATTACK_DAMAGE 节点（技能效果已结算），
// 未命中没有这一段，在使用事件里判。
void nutao_free_pp_without_shield(BattleContext* ctx, int owner) {
    if (ctx->getPet(owner).shield_bank_.total() <= 0) {
        ctx->ws.skill_pp_cost_multiplier[owner] = 0;
    }
}

// 使用攻击技能时（早于伤害结算和技能效果）：有盾 +1 永恒之水，当次攻击就享受增伤。
constexpr int kUsedAttackKey = kCanglanMarkId * 100 + 94;   // on_stage_storage：最近一次使用攻击技能的回合
void nutao_on_skill_used(BattleContext* ctx, int owner, const BattleEvent& ev) {
    if (ev.actor != owner || !onstage_has_soul_mark(ctx, owner, kCanglanMarkId)) {
        return;
    }
    if (!ctx->ws.skill_resolution_flags[owner].allowAttackDamagePipeline) {
        nutao_free_pp_without_shield(ctx, owner);
    }
    ElfPet& me = ctx->getPet(owner);
    // 1619 整招替换会先后发两次，一回合只认一次。
    const auto used = me.on_stage_storage.find(kUsedAttackKey);
    if (ev.used_attribute
        || (used != me.on_stage_storage.end() && any_int_or(used->second) == ctx->roundCount)) {
        return;
    }
    me.on_stage_storage[kUsedAttackKey] = ctx->roundCount;
    const int before = nutao_effective_water(ctx, owner);
    const int cur = nutao_pub_get(ctx->plugin_storage, kNutaoPubWater + owner);
    if (me.shield_bank_.total() <= 0 || cur >= 8) {
        return;
    }
    nutao_pub_set(ctx->plugin_storage, kNutaoPubWater + owner, cur + 1);
    if (cur + 1 >= 8) {
        nutao_pub_set(ctx->plugin_storage, kNutaoPubWaterLock + owner, 8);
    }
    ctx->ws.damage_add_pct[owner] += 25 * (nutao_effective_water(ctx, owner) - before);
}

// MOVE_RIGHT（先手权判定时点）：护盾先制 +1、水增伤、泪的无视（≥3 穿盾 / ≥4 穿攻击免疫）。
EffectResult soulmark_2343_move_right(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    ElfPet& me = ctx->getPet(owner);
    if (me.soulMark.id != kCanglanMarkId) {
        return EffectResult::kOk;
    }
    // ① 护盾状态 → 所有技能先制 +1（同束缚点的清零序，此处晚于它天然不被废）。
    if (me.shield_bank_.total() > 0) {
        ctx->ws.preemptive_level[owner] += 1;
    }
    // ② 永恒之水：每道攻击伤害 +25%（通用增伤加算槽，8 道封顶）。
    const int water = nutao_effective_water(ctx, owner);
    if (water > 0) {
        ctx->ws.damage_add_pct[owner] += 25 * water;
    }
    // ③ 蚀砚之泪 ≥3 滴：对手护盾效果失效 → 本次攻击无视护盾（ws 每回合 reset，逐次置位）。
    const int tears = nutao_tears(ctx, owner);
    if (tears >= 3) {
        ctx->ws.ignore_shield[owner] = true;
    }
    // ④ 蚀砚之泪 ≥4 滴：对手不可免疫/转化沧岚方攻击 → PENETRATE_ATTACK 窗口票
    //    （rounds=1 当回合窗口型：查询多次不失效、不消费；1926 同款通道）。
    if (tears >= 4 && g_core) {
        ctx->grant_penetration(owner, /*level=*/1, /*ignore_attack_immunity=*/true,
                               /*ignore_damage_limit=*/false, /*counts=*/0, /*rounds=*/1,
                               RuleCategory::PENETRATE_ATTACK, EffectScope::ON_STAGE,
                               /*source_effect_id=*/kCanglanMarkId);
    }
    return EffectResult::kOk;
}

// 不处于护盾状态 → 本次技能不消耗 PP（把消耗乘数清零）。
EffectResult soulmark_2343_free_pp(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1 || ctx->getPet(owner).soulMark.id != kCanglanMarkId) {
        return EffectResult::kOk;
    }
    nutao_free_pp_without_shield(ctx, owner);
    return EffectResult::kOk;
}

// AFTER_ACTION（FIRST/SECOND 两半场各挂一条）：
//   真的用了攻击技能且此刻无盾 → 对手 +1 滴蚀砚之泪。
EffectResult soulmark_2343_after_action(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    ElfPet& me = ctx->getPet(owner);
    if (me.soulMark.id != kCanglanMarkId) {
        return EffectResult::kOk;
    }
    const auto used = me.on_stage_storage.find(kUsedAttackKey);
    if (used != me.on_stage_storage.end() && any_int_or(used->second) == ctx->roundCount
        && me.shield_bank_.total() <= 0) {
        nutao_add_tears(ctx, owner, 1);
    }
    return EffectResult::kOk;
}

// 战斗阶段结束：受攻伤 → 抵挡下 1 次攻击；未受 → 恢复 25% + 等量百分比伤害。
// "当回合自身受到了攻击伤害" = red-flag：EVENT_TAKE_DAMAGE watcher 置位（红伤时点过滤）。
EffectResult soulmark_2343_arm_phase_end(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    auto& storage = ctx->getPet(owner).soulmark_storage;
    constexpr int kSlotKey = kCanglanMarkId * 100 + 92;
    if (storage.count(kSlotKey)) {
        return EffectResult::kOk;   // watcher 一次挂永久（TEAM）
    }
    storage[kSlotKey] = true;
    ctx->event_center_.register_watcher(
        EventType::EVENT_TAKE_DAMAGE, owner, ctx->roundCount,
        /*duration_rounds=*/0, /*once=*/false,
        [owner](BattleContext* wctx, const BattleEvent& ev) {
            if (!wctx || ev.target != owner || ev.amount <= 0
                || ev.damage_kind != static_cast<int>(DamageKind::NORMAL)) {
                return;
            }
            if (!onstage_has_soul_mark(wctx, owner, kCanglanMarkId)) {
                return;
            }
            wctx->ws.nutao_took_attack_damage[owner] = true;
        },
        WatcherScope::TEAM);
    return EffectResult::kOk;
}

EffectResult soulmark_2343_phase_end(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    ElfPet& me = ctx->getPet(owner);
    if (me.soulMark.id != kCanglanMarkId) {
        return EffectResult::kOk;
    }
    const int max_hp = resolve_pet_max_hp(me);
    if (ctx->ws.nutao_took_attack_damage[owner]) {
        // 抵挡下 1 次攻击（次数型 DAMAGE 免疫票，红伤管线 BLOCK 阶段消费）。
        ctx->grant_immunity(owner, ImmunityType::DAMAGE, attack_damage_coverage(),
                            /*anomaly_mask=*/0, /*duration_rounds=*/0,
                            /*source_id=*/0, /*soul_immunity=*/false,
                            EffectScope::ON_STAGE, /*counts=*/1,
                            /*source_effect_id=*/kCanglanMarkId);
    } else {
        const int before = me.hp;
        const int heal = max_hp * 25 / 100;
        if (heal > 0 && g_core && g_core->heal_amount) {
            g_core->heal_amount(ctx, owner, heal);
        }
        if (me.hp > before && g_core && g_core->deal_pink_damage) {
            g_core->deal_pink_damage(ctx, 1 - owner, me.hp - before, DamageKind::PERCENT_VALUE, owner);
        }
    }
    if (nutao_effective_water(ctx, owner) > 0 &&
        nutao_tears(ctx, owner) > 0) {
        // 战斗阶段已结束。与 2075 同属下降锁，接下来两轮生效。
        ctx->rule_center_.grant_immune(1 - owner, static_cast<int>(ImmunityType::STAT_DROP_LOCK),
            coverage_all(), 0, 2, ctx->roundCount + 1, 0, false, EffectScope::ON_STAGE,
            -1, 0, kCanglanMarkId, static_cast<int>(ImmunityTier::Modern),
            nullptr, nullptr, true, ctx->round_effect_valid_id[owner]);
    }
    ctx->ws.nutao_took_attack_damage[owner] = false;   // 回合界清旗
    return EffectResult::kOk;
}

EffectResult soulmark_2343_on_enter(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    // early 节点防双跑守卫：开局 early（activate）+ ENTER_EXIT_STAGE 桶执行各跑一次，
    // on_stage_storage 下场即清 → 每次登场恰好执行一次（加盾/清水不幂等，必须挡）。
    auto& presence = ctx->getPet(owner).on_stage_storage;
    constexpr int kPresenceKey = kCanglanMarkId * 100 + 93;
    if (presence.count(kPresenceKey)) {
        return EffectResult::kOk;
    }
    presence[kPresenceKey] = true;
    // ① 登场时获得 400 点护盾。
    //    · **priority = kSoulShieldPriority（最高）**：与其他护盾叠加时**优先被消耗**
    //      —— 官方"优先消耗登场盾"（用户 2026-09-15）。
    //    · **source_id = 魂印 id**：下面那条限粉只认**这一笔**（`quantity_of`），
    //      不能被别人叠上来的护盾把上限一起抬高。duration=0 = 破盾前持续。
    ctx->getPet(owner).shield_bank_.add(ShieldBank::kSoulShieldPriority, kCanglanEnterShield,
                                        /*source_id=*/kCanglanMarkId, /*duration=*/0);
    // 本次在场的永恒之水清零（<8 道下场不保留；8 道锁定部分在独立槽不动）。
    nutao_pub_set(ctx->plugin_storage, kNutaoPubWater + owner, 0);
    // ② 「受到的固定伤害、百分比伤害不超过此护盾的数值」→ 粉伤管线 CAP 阶段。
    auto& storage = ctx->getPet(owner).soulmark_storage;
    constexpr int kSlotKey = kCanglanMarkId * 100 + 91;
    if (storage.count(kSlotKey)) {
        return EffectResult::kOk;   // 已注册（换宠回场不重复注册）
    }
    storage[kSlotKey] = true;
    nutao_clear_marks_on_death(ctx, owner);
    ctx->event_center_.register_watcher(
        EventType::EVENT_SKILL_USED, owner, ctx->roundCount, /*duration_rounds=*/0, /*once=*/false,
        [owner](BattleContext* wctx, const BattleEvent& ev) { nutao_on_skill_used(wctx, owner, ev); },
        WatcherScope::TEAM);
    ctx->register_pink_damage_effect(
        PinkDamagePhase::CAP, owner,
        [owner](BattleContext* c, int bucket_owner) {
            if (!c || bucket_owner != owner) {
                return;
            }
            if (!onstage_has_soul_mark(c, owner, kCanglanMarkId)) {
                return;   // 换宠/失去魂印 → 该条失效
            }
            PinkDamageResolved& r = c->resolvedPink;
            if (r.target != owner || r.final <= 0) {
                return;
            }
            // ★ **只认登场那一笔**（source_id = 魂印 id），不是 `total()`：
            //   条款原文是"不超过**此**护盾的数值"——别的来源叠上来的盾不该抬高上限。
            const int shield = c->getPet(owner).shield_bank_.quantity_of(kCanglanMarkId);
            if (shield <= 0) {
                return;   // 「此护盾存在时」——这笔盾被打光/清掉就不限制
            }
            if (r.final > shield) {
                r.final = shield;
            }
        },
        // TEAM 绑定：魂印条款不随切换作废（换宠回场时这笔盾还在）。
        // 场上与否由回调里的 `onstage_has_soul_mark` 实时判，不靠 epoch。
        EffectScope::TEAM);
    return EffectResult::kOk;
}

// 2099 受伤分支与无伤分支分别按实际扣血、战斗阶段结束结算。
constexpr int kLastDamage = 209993;
EffectResult end2099(BattleContext* c,const EffectArgs& a) {
    const int s=resolve_owner_from_args(c,a);
    auto& store=c->getPet(s).on_stage_storage;
    if(store.count(kLastDamage) && any_int_or(store.at(kLastDamage))==c->roundCount)
        return EffectResult::kOk;
    bool broken=g_core->break_round_effects(c,1-s)==BreakResult::SUCCESS;
    if(g_core->clear_stat_boosts(c,1-s)>0 || broken)
        g_core->apply_anomaly_checked(c,1-s,choose_soul_range(*c,2099,0,s,1-s,0,1)?6:0,
                                    random_anomaly_duration(),s,100,ChanceSource::SoulMark);
    return EffectResult::kOk;
}
constexpr int kXiaocheMarkId = 2099;
constexpr int kXiaochePinkThreshold = 300;

EffectResult soulmark_2099_arm_beilong(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    auto& storage = ctx->getPet(owner).soulmark_storage;
    constexpr int kSlotKey = kXiaocheMarkId * 100 + 91;
    if (storage.count(kSlotKey)) {
        return EffectResult::kOk;   // arm 一次（TEAM 永久）
    }
    storage[kSlotKey] = true;
    ctx->event_center_.register_watcher(EventType::EVENT_TAKE_DAMAGE,owner,ctx->roundCount,0,false,
        [owner](BattleContext* c,const BattleEvent& e) {
            if(e.target!=owner || e.amount<=0 || !onstage_has_soul_mark(c,owner,2099)) return;
            auto kind=static_cast<DamageKind>(e.damage_kind);
            if(kind!=DamageKind::NORMAL && kind!=DamageKind::FIXED &&
               kind!=DamageKind::PERCENT && kind!=DamageKind::PERCENT_VALUE) return;
            auto& pet=c->getPet(owner);
            pet.on_stage_storage[kLastDamage]=c->roundCount;
            if(kind!=DamageKind::NORMAL || e.amount<300 || pet.hp<=0) return;
            c->grant_immunity(owner,ImmunityType::PINK_DAMAGE,coverage_all(),0,0,0,false,
                              EffectScope::ON_STAGE,1,2099);
            g_core->deal_pink_damage(c,1-owner,resolve_pet_max_hp(c->getPet(1-owner))/3,
                                     DamageKind::PERCENT_VALUE,owner);
        },WatcherScope::TEAM);
    ctx->event_center_.register_watcher(
        EventType::EVENT_TAKE_PINK_DAMAGE, owner, ctx->roundCount,
        /*duration_rounds=*/0, /*once=*/false,
        [owner](BattleContext* wctx, const BattleEvent& ev) {
            if (!wctx || ev.target != owner) {
                return;
            }
            if (!onstage_has_soul_mark(wctx, owner, kXiaocheMarkId)) {
                return;   // 换宠/失去魂印后失效
            }
            if (wctx->getPet(owner).hp <= 0) {
                return;   // 「自身体力为0时不会触发」
            }
            if (ev.amount < kXiaochePinkThreshold) {
                return;   // ★ 逐段判定：本段没到 300 就不触发
            }
            // ① 免疫下1次受到的攻击伤害（次数型 DAMAGE 免疫，由红伤管线 BLOCK 阶段消费）。
            //    本段粉伤已经落地，故只作用于**之后**的攻击。
            wctx->grant_immunity(owner, ImmunityType::DAMAGE, attack_damage_coverage(),
                                 /*anomaly_mask=*/0, /*duration_rounds=*/0,
                                 /*source_id=*/0, /*soul_immunity=*/false,
                                 EffectScope::ON_STAGE, /*counts=*/1,
                                 /*source_effect_id=*/kXiaocheMarkId);
            // ② 恢复自身最大体力的 1/3（走 heal 原语：吃封回血 + 恢复修正）
            if (g_core && g_core->heal_amount) {
                g_core->heal_amount(wctx, owner,
                                    resolve_pet_max_hp(wctx->getPet(owner)) / 3);
            }
        },
        WatcherScope::TEAM);
    return EffectResult::kOk;
}

// ── 效果注册（静态自注册：dlopen 时进本 dylib 的表）──
    // 怒涛·沧岚 2343（2026-09-24 补完）：
    //   ENTER_EXIT_STAGE = 登场 400 盾 + 粉伤 CAP + 阵亡清印记/用技能加水/受击旗 watcher；
    //   ATTACK_DAMAGE×2 = 无盾免 PP 消耗；MOVE_RIGHT = 盾先制/水增伤/泪无视；
    //   AFTER_ACTION×2 = 无盾攻击后泪+1；ROUND_END = 受攻伤/未受分支。
    // ⚠️ on_enter 必须 early=true（官方"登场时获得400点护盾"= 每次登场重发；
    //    非 early 的 ENTER_EXIT_STAGE 节点只在开局执行一次，切上场后盾不再回来
    //    ——2026-09-26 精灵王线登场语义批次统一修正，见 scenario_130 A 组）。
    SOUL_PROGRAM(2343, {SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, &soulmark_2343_on_enter,
                         /*once=*/false, /*early=*/true),
                        SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, &soulmark_2343_arm_phase_end,
                         /*once=*/false, /*early=*/false),
                        SoulMarkNodeRef(State::BATTLE_FIRST_ATTACK_DAMAGE, &soulmark_2343_free_pp),
                        SoulMarkNodeRef(State::BATTLE_SECOND_ATTACK_DAMAGE, &soulmark_2343_free_pp),
                        SoulMarkNodeRef(State::BATTLE_FIRST_MOVE_RIGHT, &soulmark_2343_move_right),
                        SoulMarkNodeRef(State::BATTLE_FIRST_AFTER_ACTION, &soulmark_2343_after_action),
                        SoulMarkNodeRef(State::BATTLE_SECOND_AFTER_ACTION, &soulmark_2343_after_action),
                        SoulMarkNodeRef(State::BATTLE_ROUND_END, &soulmark_2343_phase_end)});
    SOUL_PROGRAM(2099, {SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, &soulmark_2099_arm_beilong,false,false),
                        SoulMarkNodeRef(State::BATTLE_ROUND_END, &end2099)});

}  // namespace
