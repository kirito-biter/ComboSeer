// 神谕古王（洪荒·列奥尼达神谕 4125）魂印 —— 旧日之晷 / 宙变之殢
//
// 官方判定（语料 idx=119《机制解析—洪荒·列奥尼达（神谕）》，魂印原文以引号内为据）：
//   ① "自身使用没有上述效果的技能后获得1层旧日之晷" —— 本次登场首次使用的技能给 1 层；
//      另一途径：150（2400）消除自身当回合使用技能的记录 → 下次使用技能后再拿 1 层。
//      日晷到 5 层后，后续再获得不算"获得日晷"（影响 ③ 的分支判定）。
//   ② "回合开始时，若场上存在异常状态……" —— 双方任意一方处于异常：自身获 1/3 最大体力
//      护盾 + 附加 1 层宙变之殢（2051 明文优先于旧语料的 2 层）；双方均不处于异常：战斗阶段结束时**双方**恢复各自当前
//      护盾值的体力。
//   ③ "回合开始时，若本次在场没有获得日晷印记则战斗阶段结束时附加1回合衰弱，未触发就
//      获得3层宙变之殢" —— 没拿过日晷 → 阶段末给对手挂 1 回合衰弱；衰弱被免等未触发 → 3 层殢。
//   ④ "拥有该印记时令对手pp值为1的技能和与之类型相同的技能无效……每次在场限定触发
//      n次，n为该印记层数，至多可以触发10次" —— 实时结算（先手清 pp 也能达成拿盔）→
//      封属票 + 动态条件（判定时读对手当前所选技能 pp）；触发预算 = 层数（至多 10）。
//   ⑤ "回合开始时，自身pp损失≥12点则回满血和pp，每有1层每次在场可以触发1次" ——
//      预算包括本次在场新获得的层数，每回合至多 1 次；阈值 12 被 2401 每消逝 -1。
//   ⑥ "宙变之殢：绑定对手，下场不保留，最多5层。对手所处的异常回合数不会减少" ——
//      **冻结**（内核 anomaly_rounds_frozen：tick 延伸 + 2207 短路，见 battleContext.h）；
//      持有方（对手）切换下场即清零；N 层 = 持有方每次在场的前 N 回合造成的**非真实伤害
//      减半（只减半一次，不按层叠 100%、也不是 0.5^N）**；减伤对象是**持有方**（层数在谁
//      身上减谁的伤害）——红伤 REDUCE_PCT / 粉伤 AMP 都挂在持有方桶。
//   "旧日之晷/宙变之殢中的本次在场，均为下场重置记录" —— 在场标志在登场节点重置。
//
// 层数真相源 = int 发布槽（kOraclePubSundial/kOraclePubZhie，跨 dylib 安全），
// 见 resources/oracle_runtime.h。
#include "common.h"
#include "../oracle_runtime.h"
#include "../moves_lib/add09_carrier.h"

namespace {

// 神谕态注册键 = effect_icon 神谕版行（icon 2051）的 effect_id 2470；
// 未神谕 = 低版本行（icon 1332）effect_id 1715（神谕前"荒"，未做）。
// PetFactory 神谕开关按版本选行（K1，2026-09-24），真实装配路径从此能进本程序。
constexpr int kOracleMarkId = 2470;
constexpr int kWeaken = static_cast<int>(AbnormalStatusId::Weakness);  // 衰弱 11
constexpr int kShieldSource = 41250;                                   // 魂印盾 source_id
constexpr int kLockSource = 41251;                                     // pp1 锁封属 effect_id

OracleRuntime& oracle_rt(BattleContext* ctx, int side) {
    const int key = kOracleMarkId * 100 + side;
    auto& storage = ctx->plugin_storage;
    auto it = storage.find(key);
    if (it == storage.end()) {
        it = storage.emplace(key, OracleRuntime{}).first;
    }
    return std::any_cast<OracleRuntime&>(it->second);
}

int sundial_layers(BattleContext* ctx, int side) {
    return oracle_pub_get(ctx->plugin_storage, kOraclePubSundial + side);
}

int zhie_layers(BattleContext* ctx, int holder_side) {
    return oracle_pub_get(ctx->plugin_storage, kOraclePubZhie + holder_side);
}

void zhie_set(BattleContext* ctx, int holder_side, int layers) {
    const int clamped = layers < 0 ? 0 : (layers > 5 ? 5 : layers);
    oracle_pub_set(ctx->plugin_storage, kOraclePubZhie + holder_side, clamped);
    oracle_sync_freeze(ctx, holder_side, clamped);
}

void zhie_add(BattleContext* ctx, int holder_side, int n) {
    zhie_set(ctx, holder_side, zhie_layers(ctx, holder_side) + n);
}

// 在后备时只记对方的登场时间，不施加殢或其他战斗效果。
EffectResult track_holder(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) return EffectResult::kOk;
    const int side = resolve_owner_from_args(ctx, args);
    if (side < 0 || side > 1) return EffectResult::kOk;
    auto& st = oracle_rt(ctx, side);
    if (st.tracking_holder) return EffectResult::kOk;
    st.tracking_holder = true;
    st.holder_enter_round = ctx->roundCount;
    ctx->event_center_.register_watcher(
        EventType::EVENT_ENTER_STAGE, side, ctx->roundCount, 0, false,
        [side](BattleContext* c, const BattleEvent& ev) {
            if (ev.actor == 1 - side) {
                oracle_rt(c, side).holder_enter_round = c->roundCount;
            }
            // 词条 454、S3-2：殢绑定持有者，古王先走不解除对方的异常冻结。
            if (ev.actor == 1 - side && zhie_layers(c, 1 - side) > 0) {
                zhie_set(c, 1 - side, 0);
            }
        }, WatcherScope::TEAM);
    return EffectResult::kOk;
}

bool zhie_halves_now(BattleContext* ctx, int holder_side) {
    const int layers = zhie_layers(ctx, holder_side);
    return layers > 0 && ctx->roundCount - oracle_rt(ctx, 1 - holder_side).holder_enter_round < layers;
}

std::vector<int> non_restriction_pool() {
    std::vector<int> pool = anomaly_pool_all();
    pool.erase(std::remove_if(pool.begin(), pool.end(),
                              [](int id) {
                                  return is_restriction_abnormal_status(
                                      static_cast<AbnormalStatusId>(id));
                              }),
               pool.end());
    return pool;
}

bool selected_skill_type(BattleContext* ctx, int side, int* type_out) {
    if (!ctx || side < 0 || side > 1 || ctx->roundChoice[side][0] != 1 /*SELECT_SKILL*/) {
        return false;
    }
    const int idx = ctx->roundChoice[side][1];
    ElfPet& pet = ctx->getPet(side);
    if (idx < 0 || idx >= static_cast<int>(pet.skills.size())) {
        return false;
    }
    if (type_out) {
        *type_out = static_cast<int>(pet.skills[static_cast<std::size_t>(idx)].type);
    }
    return true;
}

// 对手（非古王方）身上是否有任意活跃异常
bool side_has_any_anomaly(BattleContext* ctx, int side) {
    if (!g_core || !g_core->has_active_anomaly) {
        return false;
    }
    for (int id = 0; id <= kOfficialAbnormalStatusMaxId; ++id) {
        if (g_core->has_active_anomaly(ctx, side, id)) {
            return true;
        }
    }
    return false;
}

// ── ④ pp=1 锁：封属票 + 动态条件（判定时读对手当前所选技能；实时结算）──
void grant_pp1_lock(BattleContext* ctx, int side) {
    // 453、列奥尼达 S3-1：每层每次在场一次，无晷时不产生可断的回合效果。
    const auto& record = oracle_rt(ctx, side);
    const int left = std::min(sundial_layers(ctx, side) + record.extra_lock_budget, 10)
        - record.lock_triggers_used;
    if (left <= 0) return;
    auto cond = [side](BattleContext* c, int user, int, bool) -> bool {
        if (!c || user != 1 - side) {
            return false;
        }
        OracleRuntime& st = oracle_rt(c, side);
        const int budget = std::min(sundial_layers(c, side) + st.extra_lock_budget, 10);
        if (st.lock_triggers_used >= budget) {
            return false;
        }
        if (c->roundChoice[user][0] != 1 /*SELECT_SKILL*/) {
            return false;
        }
        const int idx = c->roundChoice[user][1];
        ElfPet& offender = c->seerRobot[user].elfPets[c->on_stage[user]];
        if (idx < 0 || idx >= static_cast<int>(offender.skills.size())) {
            return false;
        }
        const Skills& chosen = offender.skills[static_cast<std::size_t>(idx)];
        const bool pp1 = (chosen.pp == 1);
        bool same_type = false;
        if (!pp1) {
            // "与之类型相同的技能"：存在 pp==1 的同类型技能 → 该类型全体无效
            for (const Skills& sk : offender.skills) {
                if (sk.pp == 1 && sk.type == chosen.type) {
                    same_type = true;
                    break;
                }
            }
        }
        if (!pp1 && !same_type) {
            return false;
        }
        ++st.lock_triggers_used;
        return true;
    };
    // 次数型，按本次在场的剩余预算刷新。条件票（seal_skill 不透传动态条件，
    // 直接走 RuleCenter）。覆盖键 (side, kLockSource, SEAL, SEAL_ALL) 刷新不追加。
    ctx->rule_center_.grant_seal(
        /*source_owner=*/side, /*source_slot=*/-1, /*source_effect_id=*/kLockSource,
        /*target=*/1 - side, SealKind::SEAL_ALL, /*counts=*/left, /*rounds=*/0,
        /*penetrable=*/false, EffectScope::ON_STAGE, std::move(cond),
        /*source_valid_id=*/0, /*consumed_when_pierced=*/false);
}

// ── 节点①：ENTER_EXIT_STAGE（early, STAGE）—— 登场重置在场标志 + 常驻监听 ──
EffectResult oracle_enter(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int side = resolve_owner_from_args(ctx, args);
    if (side < 0 || side > 1) {
        return EffectResult::kOk;
    }
    OracleRuntime& st = oracle_rt(ctx, side);
    // "本次在场"记录全部重置（下场重置，重新登场再次触发）
    st.gained_this_presence = false;
    st.pp_restore_budget = sundial_layers(ctx, side);
    st.pp_restored_this_round = false;
    st.lock_triggers_used = 0;
    st.extra_lock_budget = 0;
    st.arm_heal_phase_end = false;
    st.arm_weaken_phase_end = false;
    st.last_skill_type = -1;
    grant_pp1_lock(ctx, side);

    if (!st.watchers_registered) {
        st.watchers_registered = true;
        // ⑥ 粉伤/红伤半边只注册一次（进入战场节点每回合会跑，不能重复注册成多次减半）
        const int holder = 1 - side;
        ctx->register_pink_damage_effect(
            PinkDamagePhase::AMP, holder,
            [holder](BattleContext* c, int bucket_owner) {
                if (!c || bucket_owner != holder || c->resolvedPink.actor != holder
                    || c->resolvedPink.final <= 0) {
                    return;
                }
                if (!zhie_halves_now(c, holder)) {
                    return;
                }
                c->resolvedPink.final = c->resolvedPink.final * 50 / 100;
            },
            EffectScope::TEAM);
        ctx->register_damage_effect(
            DamagePhase::REDUCE_PCT, holder, DamageEffectCategory::MITIGATE,
            [holder](BattleContext* c, int bucket_owner) {
                if (!c || bucket_owner != holder) {
                    return;
                }
                DamageSnapshot& d = c->resolvedDamage;
                if (d.attackerId != holder || !d.isRed || d.isTrueDamage || d.final <= 0) {
                    return;
                }
                if (!zhie_halves_now(c, holder)) {
                    return;
                }
                d.reduce_extra(50);
            },
            EffectScope::TEAM);

        // 击败对手后时点晚于补位，先记录真正被击败的在场者的殢，不能去读替补。
        ctx->event_center_.register_watcher(
            EventType::EVENT_DEATH, side, ctx->roundCount, 0, false,
            [side](BattleContext* c, const BattleEvent& e) {
                if (e.actor != side || e.target != 1-side || e.slot != c->on_stage[1-side] ||
                    c->getPet(side).soulMark.id != kOracleMarkId) return;
                c->getPet(side).on_stage_storage[2397] = zhie_layers(c, 1-side);
            }, WatcherScope::TEAM);
    }
    return EffectResult::kOk;
}

// ── 节点②：ROUND_START（STAGE）—— pp 回满 / ②③ 分支 / pp1 锁续窗 ──
EffectResult oracle_round_start(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int side = resolve_owner_from_args(ctx, args);
    if (side < 0 || side > 1) {
        return EffectResult::kOk;
    }
    OracleRuntime& st = oracle_rt(ctx, side);
    ElfPet& host = ctx->seerRobot[side].elfPets[ctx->on_stage[side]];
    if (host.soulMark.id != kOracleMarkId) {
        return EffectResult::kOk;
    }
    host.on_stage_storage.erase(2397);
    st.pp_restored_this_round = false;
    st.arm_heal_phase_end = false;
    st.arm_weaken_phase_end = false;

    // ⑤ pp 损失 ≥ 阈值（12 - 消逝数）→ 回满血和 pp（每层 1 次/在场，每回合 1 次）
    int pp_loss = 0;
    for (const Skills& sk : host.skills) {
        if (sk.pp >= 0 && sk.maxPP > 0) {
            pp_loss += std::max(0, sk.maxPP - sk.pp);
        }
    }
    // 单篇 71，spirits/4125 countTotalDeaths：也算古王上场以前的阵亡。
    int deaths = 0;
    for (const auto& team : ctx->seerRobot)
        for (const auto& p : team.elfPets)
            if (p.id > 0 && p.hp <= 0) ++deaths;
    oracle_pub_set(ctx->plugin_storage, kOraclePubVanish + side, deaths);
    const int threshold = std::max(1, 12 - deaths);
    if (pp_loss >= threshold && st.pp_restore_budget > 0 && !st.pp_restored_this_round) {
        --st.pp_restore_budget;
        st.pp_restored_this_round = true;
        host.hp = resolve_pet_max_hp(host);
        for (Skills& sk : host.skills) {
            if (sk.pp >= 0 && sk.maxPP > 0) {
                sk.pp = sk.maxPP;
            }
        }
        ++st.extra_lock_budget;   // "可无效次数额外+1"
    }

    // ② 场上有异常 → 1/3 护盾 + 1 层殢；否则阶段末双方按护盾值回血
    const bool field_anomaly =
        side_has_any_anomaly(ctx, 0) || side_has_any_anomaly(ctx, 1);
    if (field_anomaly) {
        const int shield = std::max(1, resolve_pet_max_hp(host) / 3);
        host.shield_bank_.add(ShieldBank::kSoulShieldPriority, shield, kShieldSource, /*duration=*/1);
        zhie_add(ctx, 1 - side, 1);
    } else {
        st.arm_heal_phase_end = true;
    }

    //
    st.arm_weaken_phase_end = !st.gained_this_presence;

    grant_pp1_lock(ctx, side);   // 续窗
    return EffectResult::kOk;
}

// ── 节点③：ROUND_END（STAGE）—— 阶段末收尾：双方按护盾值回血 / 对手衰弱 ──
EffectResult oracle_round_end(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int side = resolve_owner_from_args(ctx, args);
    if (side < 0 || side > 1) {
        return EffectResult::kOk;
    }
    OracleRuntime& st = oracle_rt(ctx, side);
    if (st.arm_heal_phase_end) {
        st.arm_heal_phase_end = false;
        for (int s = 0; s < 2; ++s) {
            ElfPet& pet = ctx->seerRobot[s].elfPets[ctx->on_stage[s]];
            const int shield = pet.shield_bank_.total();
            if (shield > 0 && g_core && g_core->heal_amount) {
                g_core->heal_amount(ctx, s, shield);
            }
        }
    }
    //
    if (st.arm_weaken_phase_end && !st.gained_this_presence && ctx->getPet(1 - side).hp > 0) {
        st.arm_weaken_phase_end = false;
        if (g_core && g_core->apply_anomaly) {
            // ⚠️ 回合末附着 +1：ROUND_END 时 roundCount 还停在当回合，"1 回合"要
            //    从下一回合起算 → duration 传 2（derive_anomaly 同款 convention）。
            auto result = g_core->apply_anomaly(ctx, 1 - side, kWeaken, /*duration=*/1 + 1, /*actor=*/side);
            if (!anomaly_triggered(result)) zhie_add(ctx, 1 - side, 3);
        }
    }
    return EffectResult::kOk;
}

// ── 节点④：AFTER_ACTION（STAGE）—— 第一段完整结算 + 日晷层 ──
EffectResult oracle_after_action(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int side = resolve_owner_from_args(ctx, args);
    if (side < 0 || side > 1) {
        return EffectResult::kOk;
    }
    OracleRuntime& st = oracle_rt(ctx, side);
    int cur_type = -1;
    if (!selected_skill_type(ctx, side, &cur_type)) {
        return EffectResult::kOk;
    }
    //
    const bool clear = oracle_pub_get(ctx->plugin_storage, kOraclePubClearFirstUse + side) != 0;
    oracle_pub_set(ctx->plugin_storage, kOraclePubClearFirstUse + side, 0);
    const int last_type = st.last_skill_type;
    const int opp = 1 - side;
    ElfPet& me = ctx->getPet(side);
    if (last_type < 0) {
        // 没有"上述效果"的技能：获得 1 层旧日之晷（5 层封顶；封顶后不算"获得日晷"）
        const int layers = sundial_layers(ctx, side);
        if (layers < 5) {
            oracle_pub_set(ctx->plugin_storage, kOraclePubSundial + side, layers + 1);
            st.gained_this_presence = true;
            grant_pp1_lock(ctx, side);
            ++st.pp_restore_budget; // 453 当次在场获得的晷自下一轮即可恢复
        }
    } else {
        // 不同类型技能使用后：恢复最大体力 1/3，并附加等量（实际恢复量）百分比伤害
        if (cur_type != last_type) {
            const int max_hp = resolve_pet_max_hp(me);
            if (max_hp > 0 && g_core && g_core->heal_amount) {
                (void)g_core->heal_amount(ctx, side, std::max(1, max_hp / 3));
                const int healed = ctx->ws.last_heal_amount[side];
                if (healed > 0 && g_core->deal_pink_damage) {
                    (void)g_core->deal_pink_damage(ctx, opp, healed,
                                                   DamageKind::PERCENT_VALUE, side);
                }
            }
        }
        // 拥有上述效果的技能后：随机附加 1 种非限制类异常；未触发 → 吸取对手最大体力 1/3
        int landed = 0;
        if (g_core && g_core->attach_random_anomalies) {
            const RandomAnomalyResult res = g_core->attach_random_anomalies(
                ctx, opp, non_restriction_pool(), /*count=*/1, /*probability_pct=*/100,
                side, ChanceSource::SoulMark);
            landed = res.landed;
        }
        if (landed == 0 && g_core && g_core->drain_hp) {
            (void)g_core->drain_hp(ctx, side, opp, 3);
        }
    }
    st.last_skill_type = clear && ctx->getPet(opp).hp > 0 ? -1 : cur_type;
    return EffectResult::kOk;
}

// ── 节点⑤：MOVE_RIGHT（early）—— 同类型技能先制+1 且增伤50% ──
EffectResult oracle_move_right(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int side = resolve_owner_from_args(ctx, args);
    if (side < 0 || side > 1) {
        return EffectResult::kOk;
    }
    int cur_type = -1;
    if (!selected_skill_type(ctx, side, &cur_type)) {
        return EffectResult::kOk;
    }
    const int last_type = oracle_rt(ctx, side).last_skill_type;
    if (last_type < 0 || cur_type != last_type) {
        return EffectResult::kOk;
    }
    ctx->ws.preemptive_level[side] += 1;
    ctx->ws.damage_add_pct[side] += 50;
    return EffectResult::kOk;
}

}  // namespace

SOUL_PROGRAM(kOracleMarkId,
             {SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, &track_holder,
                              /*once=*/false, /*early=*/true, SoulScope::ROSTER),
              SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, &oracle_enter,
                              /*once=*/false, /*early=*/true, SoulScope::STAGE),
              SoulMarkNodeRef(State::BATTLE_ROUND_START, &oracle_round_start,
                              /*once=*/false, /*early=*/false, SoulScope::STAGE),
              SoulMarkNodeRef(State::BATTLE_ROUND_END, &oracle_round_end,
                              /*once=*/false, /*early=*/false, SoulScope::STAGE),
              SoulMarkNodeRef(State::BATTLE_FIRST_AFTER_ACTION, &oracle_after_action,
                              /*once=*/false, /*early=*/false, SoulScope::STAGE),
              SoulMarkNodeRef(State::BATTLE_SECOND_AFTER_ACTION, &oracle_after_action,
                              /*once=*/false, /*early=*/false, SoulScope::STAGE),
              SoulMarkNodeRef(State::BATTLE_FIRST_MOVE_RIGHT, &oracle_move_right,
                              /*once=*/false, /*early=*/false, SoulScope::STAGE)});
