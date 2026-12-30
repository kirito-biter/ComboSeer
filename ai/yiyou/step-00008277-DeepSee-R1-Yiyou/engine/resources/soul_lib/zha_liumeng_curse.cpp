// 秒杀 · 咒怨族（咤克斯 2378、琉梦 2386）——共享 curse_stack.h 咒怨体系
//
// （2026-09-17 从 lib_1.cpp 按家族拆分；代码零改动，行为由全量场景回归守护。）
#include "common.h"
#include "add17_hope.h"
#include "../curse_stack.h"

namespace {

// ── 湮灭之主·咤克斯 2378（秒杀/咒怨体系；4399 图鉴问答页原文为准）──
// 2026-09-26 起全子句落地（(boss无效) 不建模——引擎无 boss 概念，织焰 4696 同口径）：
//   ① 战斗开始：对方每有 1 个拥有瞬杀特性的精灵 → +1 魔王咒怨（至多 6 层）。
//      官方判据 = 特性 Eid **32/151**（不是魂印文本；特兰西等极少数魂印也会被检测，v1 只查特性）。
//   ② 全队秒杀转化：「自身位于出战背包时，对方的秒杀效果改为使咤获得1层魔王咒怨」
//      → 置本方 hp_zero_converted：对方秒杀打我方被原语短路（EVENT_HP_TO_ZERO blocked=true），
//      watcher 收到 blocked 事件后给**咤自己那只 pet**（可能在场下）+1 层。
//   ③ 「自身触发秒杀时，额外选择对方所有体力与原本秒杀目标相等的精灵为目标」
//      → 有咒怨才追加同体力后备目标，每个目标分别经秒杀原语和死亡拦截。
//   ④ 「对手使用技能时」：满体力 → 消对手回合类效果与能力提升；不满体力 → 护盾护罩
//      （已损失体力 50%）+ 战斗阶段结束回血=盾罩之和。
//   ⑤ 「自身击败对手时」：全能力值（含体力上限，2026-09-28 口径）每次 +35 可叠 + 2 层咒怨。
//   ⑥ 「自身被击败时」：对手体力上限 -35%（本轮新增）。
// 魔王咒怨效果本体（5%/层 通用增减伤、3%/层 保底、10 层免控）在 effects/curse_stack.h 共享层。
constexpr int kZhaMarkId = 2378;

void zha_register_defeated_max_hp_cut(BattleContext* ctx, int owner, int zha_slot);
EffectResult zha_before_hit(BattleContext*, const EffectArgs&);
constexpr int kChainKills = kZhaMarkId * 100 + 93;
constexpr int kHealRound = kZhaMarkId * 100 + 94;

EffectResult soulmark_2378_arm_zhaxikes(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    const int zha_slot = ctx->find_pet_with_soulmark(owner, kZhaMarkId);
    if (zha_slot < 0) {
        return EffectResult::kOk;   // 咤不在出战背包（阵亡/消逝）→ 整个体系不开
    }
    auto& zha_storage = ctx->seerRobot[owner].elfPets[zha_slot].soulmark_storage;
    constexpr int kSlotKey = kZhaMarkId * 100 + 91;
    if (zha_storage.count(kSlotKey)) {
        return EffectResult::kOk;   // arm 一次（ROSTER 节点：首回合对全队 6 槽各调一次，幂等）
    }
    zha_storage[kSlotKey] = true;
    ensure_curse_wiring(ctx, g_core);   // 咒怨共享接线（幂等）：增减伤/FLOOR/免控检测器/无效出口钩子

    // ⑥ 被击败 → 对手体力上限 -35%（EVENT_DEATH watcher，函数定义见下方）。
    zha_register_defeated_max_hp_cut(ctx, owner, zha_slot);

    // DES 476。挂到实际出手方的两个命中前时点，控制、死亡和非技能动作不会到达。
    // 同 4599 的镜像注册，换人不撤监听，执行时核对在场主体。
    for (State st : {State::BATTLE_FIRST_BEFORE_SKILL_HIT, State::BATTLE_SECOND_BEFORE_SKILL_HIT}) {
        Effect wrapper(kZhaMarkId * 100 + 90, 0, 1 - owner, -1,
                       EffectArgs(std::vector<int>{owner, 1 - owner, zha_slot}), &zha_before_hit);
        auto ce = std::make_unique<ContinuousEffect>(wrapper, st, 1 - owner, -1, ctx->roundCount);
        ce->source_id_ = kZhaMarkId;
        ce->scope_ = EffectScope::TEAM;
        ctx->register_soulmark_effect(st, 1 - owner, std::move(ce));
    }

    // ① 扫描对方全队瞬杀特性（官方 Eid 32/151；名字兜底），至多 6 层。
    const int enemy = 1 - owner;
    int instant_kill_pets = 0;
    for (int slot = 0; slot < 6; ++slot) {
        const CommonTrait& trait = ctx->seerRobot[enemy].elfPets[slot].commonTrait;
        if (trait.effect_id == 32 || trait.effect_id == 151 || trait.name == "瞬杀") {
            ++instant_kill_pets;
        }
    }
    if (instant_kill_pets > 6) {
        instant_kill_pets = 6;
    }
    add_curse_stacks_slot(ctx, owner, zha_slot, instant_kill_pets);

    // ② 全队秒杀转化（咤在背包即开；阵亡不清——官方「咤正常死亡并不影响」；
    //    消逝清：下方 EVENT_VANISH watcher，"位于出战背包"在消逝后不再成立）。
    ctx->set_hp_zero_conversion(owner, true);

    // ②' 消逝推送清理：咤被消逝 → 关掉全队秒杀转化（hp_zero_converted 是**原始语**
    //    force_hp_to_zero 直接读的，光靠 ③ watcher 的火时守卫拦不住转化本身）。
    //    死亡不清（官方"正常死亡不影响"）；EVENT_VANISH 必发（071），无需对账。
    ctx->event_center_.register_watcher(
        EventType::EVENT_VANISH, owner, ctx->roundCount, /*duration_rounds=*/0,
        /*once=*/false,
        [owner, zha_slot](BattleContext* wctx, const BattleEvent& ev) {
            if (!wctx || ev.target != owner || ev.slot != zha_slot) {
                return;
            }
            wctx->set_hp_zero_conversion(owner, false);
        },
        WatcherScope::TEAM);

    // ③ 秒杀事件 watcher：被转化（+1）/ 成功连锁（+2 + 同体力归零）。
    ctx->event_center_.register_watcher(
        EventType::EVENT_HP_TO_ZERO, owner, ctx->roundCount, /*duration_rounds=*/0,
        /*once=*/false,
        [owner, zha_slot](BattleContext* wctx, const BattleEvent& ev) {
            if (!wctx) {
                return;
            }
            // 体系有效性只认"咤这只宠还在阵容里且魂印仍是它"——官方口径「咤正常死亡
            // 并不影响」（find_pet_with_soulmark 会按 hp>0 过滤，故这里不用它；
            // is_vanished 只剔消逝、阵亡照算，2026-09-19 消逝机制落地后补上这道守卫）。
            if (wctx->is_vanished(owner, zha_slot)
                || wctx->seerRobot[owner].elfPets[zha_slot].soulMark.id != kZhaMarkId) {
                return;
            }
            if (ev.blocked) {
                // 对方秒杀打我方被转化（事件 target 必须是我方宠）。
                if (ev.target == owner) {
                    add_curse_stacks_slot(wctx, owner, zha_slot, 1);
                }
                return;
            }
            // 只从原目标发起一次。后备事件保留给其他监听者，不再展开。
            if (ev.actor != owner || ev.target != 1 - owner || ev.slot != wctx->on_stage[ev.target]
                || wctx->on_stage[owner] != zha_slot || wctx->getPet(owner).hp <= 0
                || wctx->last_landed_hit[ev.target][ev.slot].actor_slot != zha_slot
                || get_curse_stacks_slot(wctx, owner, zha_slot) <= 0) return;
            auto& foes = wctx->seerRobot[ev.target].elfPets;
            unsigned targets = 0;
            for (int slot = 0; slot < 6; ++slot) {
                if (slot != ev.slot && foes[slot].hp == ev.amount) targets |= 1u << slot;
            }
            auto& stash = wctx->getPet(owner).on_stage_storage;
            for (int slot = 0; slot < 6; ++slot) {
                if (!(targets & (1u << slot))) continue;
                if (g_core->force_hp_to_zero_at(wctx, ev.target, slot, owner) == HpZeroResult::EXECUTED
                    && foes[slot].hp <= 0) {
                    stash[kChainKills] = any_int_or(stash[kChainKills]) + 1;
                }
            }
        },
        WatcherScope::TEAM);
    return EffectResult::kOk;
}

// ── 2378 击败+2（击杀时点 STAGE 节点，2026-09-20 主体化改版）──
// 「自身击败对手时……获得2层魔王咒怨」（4399 图鉴页）。
// 以 args[2] 主体槽为层数落点（原注册主体=咤自己；阿尔忒弥斯副本=她——咒怨层本来就是
// per-pet 存储，管线三件套实时读登场宠层数，她持层自动吃收益）。
// ⚠️ 守卫只查"主体未消逝"，**不查 soulMark.id**（阿尔忒弥斯的魂印 id 永远不是 2378，
//    查身份会把副本错杀成 no-op）。归因走 find_defeated_foe_slot（last_damage_actor）。
// ── 2378 各子句的存储键（2026-09-26 补齐剩余子句时新增）──
constexpr int kZhaStatBoostKey = kZhaMarkId * 100 + 92;   // soulmark_storage：击杀计数（int，2026-09-28 从 bool 旗标改）
constexpr int kZhaShieldSourceId = kZhaMarkId * 100 + 95; // 盾/罩槽 source_id
constexpr int kZhaStatBoostValue = 35;
EffectResult soulmark_2378_defeat_bonus(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    const int subject_slot = resolve_subject_slot_from_args(args);
    if (owner < 0 || owner > 1 || subject_slot < 0) {
        return EffectResult::kOk;
    }
    if (ctx->is_vanished(owner, subject_slot)) {
        return EffectResult::kOk;   // 主体已消逝（消逝断供口径）
    }
    ElfPet& subject = ctx->seerRobot[owner].elfPets[subject_slot];
    auto& stash = subject.on_stage_storage;
    int count = 0;
    if (auto it = stash.find(kChainKills); it != stash.end()) {
        count = any_int_or(it->second);
        stash.erase(it);
    }
    const int foe = find_defeated_foe_slot(ctx, owner);
    if (foe >= 0 && ctx->last_landed_hit[1 - owner][foe].actor_slot == subject_slot) ++count;
    if (!count || subject.hp <= 0 || ctx->on_stage[owner] != subject_slot) return EffectResult::kOk;
    add_curse_stacks_slot(ctx, owner, subject_slot, 2 * count);
    // 2026-09-28 用户口径，每只独立累计，含上限且不补当前体力。
    // 直接持久化六维，换入与回合开始都从同一份面板重基，无需另行叠写。
    auto& kills = subject.soulmark_storage[kZhaStatBoostKey];
    kills = any_int_or(kills) + count;
    // numericalProperties[HP] 是当前体力的引用，不能一起增加。
    subject.numericalBase[NumericalPropertyIndex::HP] += kZhaStatBoostValue * count;
    for (auto attr : {NumericalPropertyIndex::PHYSICAL_ATTACK, NumericalPropertyIndex::SPECIAL_ATTACK,
                      NumericalPropertyIndex::DEFENSE, NumericalPropertyIndex::SPECIAL_DEFENSE,
                      NumericalPropertyIndex::SPEED}) {
        subject.numericalBase[attr] += kZhaStatBoostValue * count;
        subject.numericalProperties[attr] += kZhaStatBoostValue * count;
        ctx->ws.battle_attrs[owner][attr] += kZhaStatBoostValue * count;
    }
    return EffectResult::kOk;
}

// ── 2378 被击败 → 对手体力上限 -35%（EVENT_DEATH watcher，2026-09-26）──
// "自身被击败时，令对手的体力上限减少35%"。捕获点 = **EVENT_DEATH**（被击败时亡语的
// 通行做法：BATTLE_DEFEAT_STATUS 桶每回合空跑、无死亡语义，插件侧无人用它；死亡漏斗
// 的 ev.target/ev.slot 精确到"哪只死了"，ev.actor = 击杀方）。走 reduce_max_hp_pct
// 原语（官方取整：削减向上、下限钳 1、永不触发消逝）。
// ⚠️ 消逝不发 EVENT_DEATH → 被消逝不触发（消逝本就不是"被击败"）。
// (boss无效)：引擎暂无 boss 概念，不设例外（织焰 4696 同口径）。
void zha_register_defeated_max_hp_cut(BattleContext* ctx, int owner, int zha_slot) {
    ctx->event_center_.register_watcher(
        EventType::EVENT_DEATH, owner, ctx->roundCount, /*duration_rounds=*/0,
        /*once=*/false,
        [owner, zha_slot](BattleContext* wctx, const BattleEvent& ev) {
            if (!wctx || ev.target != owner || ev.slot != zha_slot) {
                return;   // 只认"咤自己这只"的死亡
            }
            if (wctx->is_vanished(owner, ev.slot)) {
                return;
            }
            if (!g_core || !g_core->reduce_max_hp_pct) {
                return;
            }
            const int opp = 1 - owner;
            (void)g_core->reduce_max_hp_pct(wctx, opp, wctx->on_stage[opp], 35, 1);
        },
        WatcherScope::TEAM);
}

// ── 2378 "对手使用技能时"（满体力双消 / 不满体力护盾护罩+阶段末回血）──
// 行动开始的异常扣血已结算（原场景132 B3）。封属使技能无效，仍属使用（DES 433、技能效果 478）。
EffectResult zha_before_hit(BattleContext* ctx, const EffectArgs& args) {
    const int owner = resolve_owner_from_args(ctx, args);
    if (ctx->on_stage[owner] != resolve_subject_slot_from_args(args)) return EffectResult::kOk;
    ElfPet& me = ctx->getPet(owner);
    if (me.hp <= 0 || me.soulMark.id != kZhaMarkId) return EffectResult::kOk;
    const int max_hp = me.numericalBase[NumericalPropertyIndex::HP];
    const int opp = 1 - owner;
    if (max_hp > 0 && me.hp >= max_hp) {
        // 满体力双消：两件事并列执行，消回合的成败不影响消提升（模板无"成功则"子句）。
        if (g_core && g_core->break_round_effects) {
            (void)g_core->break_round_effects(ctx, opp);
        }
        if (g_core && g_core->clear_stat_boosts) {
            (void)g_core->clear_stat_boosts(ctx, opp);
        }
        return EffectResult::kOk;
    }
    // 不满体力：护盾 + 护罩各 = 已损失体力值 50%（向下取整），随后回血 = 盾罩之和。
    // 魂印专属优先级（kSoulShieldPriority，吸收时先于普通盾被消耗）；同 source 反复
    // 获得按**新条目**累加（Bank 8 槽上限，超出的静默丢弃——官方叠加口径无实证，见交接）。
    const int grant = (max_hp - me.hp) / 2;
    if (grant > 0) {
        me.shield_bank_.add(ShieldBank::kSoulShieldPriority, grant, kZhaShieldSourceId,
                            /*duration=*/0);
        me.hood_bank_.add(ShieldBank::kSoulShieldPriority, grant, kZhaShieldSourceId,
                          /*duration=*/0);
    }
    me.on_stage_storage[kHealRound] = ctx->roundCount;
    return EffectResult::kOk;
}

// DES 317。只在触发当轮的战斗阶段结束按届时剩余盾罩回复，阶段中断不顺延。
EffectResult soulmark_2378_opp_skill_round_end(BattleContext* ctx, const EffectArgs& args) {
    const int owner = resolve_owner_from_args(ctx, args);
    auto& me = ctx->getPet(owner);
    auto it = me.on_stage_storage.find(kHealRound);
    if (it == me.on_stage_storage.end() || any_int_or(it->second) != ctx->roundCount || me.hp <= 0)
        return EffectResult::kOk;
    me.on_stage_storage.erase(it);
    const int total = me.shield_bank_.total() + me.hood_bank_.total();
    if (total > 0 && g_core && g_core->heal_amount) {
        (void)g_core->heal_amount(ctx, owner, total);
    }
    return EffectResult::kOk;
}

// 第五 37914 的 PP 转咒怨由 2295 处理。37913 是大招，见 221009_31 T5–6。

// ── 琉梦 2386（希望之花/危机感；4399 图鉴问答页原文为准）──
// 原文要点：
//   「战斗开始时，自身种下希望之花，且除此特性外对方精灵每有一个含有"秒杀"的特性，
//     己方危机感+1」（危机感初始 1、战斗中恒常存在）
//   「希望之花：每回合结束后己方每有1点危机感成长2点，成长至100点时转化为希望；
//     己方精灵被秒杀效果击败时希冀之种摧毁且对手所有技能PP值归0」
//   「希望：己方免疫秒杀；己方受到的攻击伤害、固定伤害、百分比伤害额外减少25%；
//     己方每回合首次进入异常状态时消除对手回合类效果」
//
// 本节点做"种花 + 危机感扫描 + 秒杀监听 + 成熟转希望"骨架（用户 2026-09-16 定的结构）：
//   · 状态放琉梦自己的 soulmark_storage（ROSTER：琉梦场下花仍在）；
//   · 秒杀 watcher 在种花时注册、id 存 any——成熟或被摧毁时 remove_watcher + 抹掉 any 槽；
//   · 成熟 = grant 永久 TEAM 的 INSTANT_KILL 免疫票（RuleCenter：己方免疫秒杀）。
// 希望、登场和天敌分支见 add17_hope.h。
//   危机感只扫通用特性 Eid32/151 + 魂印描述含"秒杀/瞬杀"字眼（对方琉梦自身除外）。
constexpr int kLiumengMarkId = 2386;

struct LiumengHopeState {
    int danger = 1;          // 危机感（初始 1）
    int flower = 1;          // 希望之花成长值（初始 1，始终奇数 2n+1）
    bool matured = false;    // 已转化为"希望"
    int kill_watcher_id = -1;
};

EffectResult soulmark_2386_arm_liumeng(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    const int lm_slot = ctx->find_pet_with_soulmark(owner, kLiumengMarkId);
    if (lm_slot < 0) {
        return EffectResult::kOk;
    }
    auto& storage = ctx->seerRobot[owner].elfPets[lm_slot].soulmark_storage;
    constexpr int kSlotKey = kLiumengMarkId * 100 + 91;
    if (storage.count(kSlotKey)) {
        return EffectResult::kOk;   // 已种花（ROSTER 节点对 6 槽各调一次，幂等）
    }

    // ① 危机感扫描：对方通用特性 Eid32/151 + 魂印描述含"秒杀/瞬杀"字眼（对方琉梦自身除外）。
    const int enemy = 1 - owner;
    int danger = 1;
    for (int slot = 0; slot < 6; ++slot) {
        const ElfPet& pet = ctx->seerRobot[enemy].elfPets[slot];
        const CommonTrait& trait = pet.commonTrait;
        const bool trait_kill = trait.effect_id == 32 || trait.effect_id == 151
                             || trait.name == "瞬杀";
        const bool soul_kill = pet.soulMark.id != kLiumengMarkId
                            && (pet.soulMark.description.find("秒杀") != std::string::npos
                                || pet.soulMark.description.find("瞬杀") != std::string::npos);
        danger += int(trait_kill) + int(soul_kill);
    }
    LiumengHopeState hs;
    hs.danger = danger;
    storage[hope17::danger] = danger;

    // ② 秒杀监听：己方任一精灵被秒杀击败（blocked=false、target=己方）
    //    → 希冀之种摧毁（抹 any 槽 + 摘监听）+ 对手所有技能 PP 归 0。
    hs.kill_watcher_id = ctx->event_center_.register_watcher(
        EventType::EVENT_HP_TO_ZERO, owner, ctx->roundCount, /*duration_rounds=*/0,
        /*once=*/false,
        [owner, lm_slot, kSlotKey](BattleContext* wctx, const BattleEvent& ev) {
            if (!wctx || ev.target != owner || ev.blocked) {
                return;
            }
            // 不查存活：己方**任一**精灵被秒杀击败都摧毁希冀之种（含琉梦自己被秒杀）。
            if (wctx->seerRobot[owner].elfPets[lm_slot].soulMark.id != kLiumengMarkId) {
                return;
            }
            auto& st = wctx->seerRobot[owner].elfPets[lm_slot].soulmark_storage;
            auto it = st.find(kSlotKey);
            if (it == st.end()) {
                return;
            }
            const auto h = std::any_cast<LiumengHopeState>(it->second);
            if (h.matured) {
                return;   // 已为"希望"：己方免疫秒杀，此事件正常到不了这里
            }
            wctx->event_center_.remove_watcher(h.kill_watcher_id);
            st.erase(it);
            // 对手所有技能 PP 归 0（pp_reduce 传一个大于任何 max_pp 的值）。
            if (g_core && g_core->pp_reduce) {
                g_core->pp_reduce(wctx, 1 - owner, 9999);
            }
        },
        WatcherScope::TEAM);

    storage[kSlotKey] = hs;
    ensure_curse_wiring(ctx, g_core);   // 琉梦也可能拿到咒怨（被秒杀击败→第五+10层），接线共享
    return EffectResult::kOk;
}

// 每回合结束的成长节点（ROSTER：琉梦场下花也成长）：flower += 2×危机感；满 100 转希望。
EffectResult soulmark_2386_grow_liumeng(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    // 希望之花属于己方。琉梦消耗体力退场后，已种下的花仍为接替者成长。
    int lm_slot = -1;
    for (int i = 0; i < 6; ++i) {
        if (ctx->seerRobot[owner].elfPets[i].soulMark.id == kLiumengMarkId) {
            lm_slot = i;
            break;
        }
    }
    if (lm_slot < 0) {
        return EffectResult::kOk;
    }
    auto& storage = ctx->seerRobot[owner].elfPets[lm_slot].soulmark_storage;
    constexpr int kSlotKey = kLiumengMarkId * 100 + 91;
    auto it = storage.find(kSlotKey);
    if (it == storage.end()) {
        return EffectResult::kOk;   // 希冀之种已被摧毁
    }
    LiumengHopeState& hs = std::any_cast<LiumengHopeState&>(it->second);
    if (hs.matured) {
        return EffectResult::kOk;
    }
    hs.flower += 2 * any_int_or(storage[hope17::danger]);
    if (hs.flower >= 100) {
        hs.flower = 100;
        hs.matured = true;
        storage[hope17::matured] = 1;   // 第五技能 2305 跨插件只读这一格
        hope17::mature(ctx, owner, lm_slot);
        // 转化为希望：摘秒杀监听（已成熟的花不再会被秒杀摧毁），授**永久 TEAM** 免秒杀票。
        ctx->event_center_.remove_watcher(hs.kill_watcher_id);
        hs.kill_watcher_id = -1;
        ctx->grant_immunity(owner, ImmunityType::INSTANT_KILL, /*coverage=*/~0ULL,
                           /*anomaly_mask=*/0, /*duration_rounds=*/0,
                           /*source_id=*/kLiumengMarkId, /*soul_immunity=*/false,
                           EffectScope::TEAM);
    }
    return EffectResult::kOk;
}

// ── 效果注册（静态自注册：dlopen 时进本 dylib 的表）──
    // 湮灭之主·咤克斯 2378：
    //   ① ENTER_EXIT_STAGE（ROSTER）：arm 一次（soulmark_storage 幂等）——扫描瞬杀+
    //     咒怨、置全队秒杀转化、注册 EVENT_HP_TO_ZERO watcher（秒杀转化+1 / 连锁归零）。
    //   ② OPPONENT_DEFEAT_STATUS（STAGE）：击败+2 层 + 面板+35 旗标，主体=args[2] 槽、
    //     槽级归因——咤下场节点即不在桶（"自身击败"语义），阿尔忒弥斯的副本扫的也是这个节点。
    //   ③ 命中前由 arm 镜像注册，④ ROUND_END 只负责回复。
    SOUL_PROGRAM(kZhaMarkId, {SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, &soulmark_2378_arm_zhaxikes,
                         /*once=*/false, /*early=*/false, SoulScope::ROSTER),
         SoulMarkNodeRef(State::BATTLE_OPPONENT_DEFEAT_STATUS, &soulmark_2378_defeat_bonus,
                         /*once=*/false, /*early=*/false, SoulScope::STAGE),
         SoulMarkNodeRef(State::BATTLE_ROUND_END, &soulmark_2378_opp_skill_round_end,
                         /*once=*/false, /*early=*/false, SoulScope::STAGE)});
    // 琉梦 2386：ROSTER。① ENTER_EXIT_STAGE 种花（危机感扫描 + 秒杀监听）；
    //   ② OLD_ROUND_END_2 成长（flower += 2×危机感，满 100 转希望 → 永久 TEAM 免秒杀票）。
    SOUL_PROGRAM(kLiumengMarkId, {SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, &soulmark_2386_arm_liumeng,
                         /*once=*/false, /*early=*/false, SoulScope::ROSTER),
         SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, &hope17::enter, false, true, SoulScope::STAGE, true),
         SoulMarkNodeRef(State::BATTLE_ROUND_END, &hope17::after, false, false, SoulScope::STAGE, true),
         SoulMarkNodeRef(State::BATTLE_ROUND_START, &hope17::begin, false, false, SoulScope::STAGE, true),
         SoulMarkNodeRef(State::BATTLE_FIRST_MOVE_RIGHT, &hope17::priority, false, false, SoulScope::STAGE, true),
         SoulMarkNodeRef(State::BATTLE_OLD_ROUND_END_2, &soulmark_2386_grow_liumeng,
                         /*once=*/false, /*early=*/false, SoulScope::ROSTER)});

}  // namespace
