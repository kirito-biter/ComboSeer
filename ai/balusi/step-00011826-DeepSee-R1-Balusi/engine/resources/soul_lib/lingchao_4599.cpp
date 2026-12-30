// 灵巢之主·索杰德尔 4599 —— 命起/魂落 标记机 + 击败转移族（完整版）
//
// 官方魂印（4399 图鉴问答页 pet_id 4599；机制解析 = 语料 idx=389）：
//   ① 战斗开始时自身获得2层命起、2层魂落，战斗中二者层数之和恒为4，当其中一项层数
//      增加/减少时，另一项会同步减少/增加；自身出战时2回合内免疫己方上只精灵下场时
//      所处的异常状态，所处异常数达到4时改为所有异常状态
//   ② 对手使用威力不高于0的攻击技能时减少1层命起并令对手睡眠，未触发则免疫对手此次
//      攻击，自身每有1层命起威力阈值提升40，自身使用威力不高于0的攻击技能后减少1层
//      魂落并令对手睡眠，未触发则附加对手最大体力1/3的百分比伤害，自身每有1层魂落
//      威力阈值提升40
//   ③ 自身未击败对手时，若自身命起层数不低于魂落则恢复最大体力的1/4，魂落层数不低于
//      命起则恢复所有技能1点PP值，层数相等时己方免疫下次受到的异常状态
//   ④ 击败对手时，对手下场后所处的异常状态、能力下降状态转移给下只出战精灵
//
//
// 攻防分别按魂落、命起计，进攻在技能后，防守在命中前。平层免疫可传。
#include "../lingchao_layers.h"
#include "../moves_lib/add09_carrier.h"

#include "common.h"

namespace {

// ⚠️ 注册键 = effect_icon.effect_id（装配层 SoulMark.id 按 effect_id 查程序表）。
//    4599 是 monster id，只用于命名与注释——错键会让程序在真实对局挂不上
//    （2026-09-27 修复；effect_id 取自 unity 库 effect_icon 1805 行 [4599]→2193）。
constexpr int kLingchaoMarkId = 2193;
// 命起/魂落层数的存储键与"和恒 4"常量**单一真相源** = effects/lingchao_layers.h
// （技能侧 moves_lib 也 include 同一份；照 curse_stack.h 的共享层先例）。
constexpr int kLayerSum = kLingchaoLayerSum;
constexpr int kThresholdPerLayer = 40;

// 宿主 soulmark_storage / ctx plugin_storage 槽（与魂印 mark*100+n 系键错开）。
constexpr int kMingqiKey = kLingchaoMingqiKey;   // 宿主 storage：命起层数（共享头定义）
constexpr int kHunluoKey = kLingchaoHunluoKey;   // 宿主 storage：魂落层数
constexpr int kArmGuardKey = 990459923;      // plugin_storage[+side]：arm/watcher/block 接线守卫
constexpr int kLastAnomaliesKey = 990459925; // plugin_storage[+side]：上只己方宠异常快照
constexpr int kTransferPendingBase = 990459931; // +foe：击败转移挂账
constexpr int kTransferWatchBase = 990459941;   // +foe：转移 watcher 旗

struct DefeatTransfer {
    std::vector<std::pair<int, int>> anomalies;  // {status_id, 剩余回合(≥1)}
    std::vector<std::pair<int, int>> drops;      // {stat, 负等级值(<0)}
};

// ── 层数机（和恒 4；改一边另一边镜像）────────────────────────────
int get_layers(BattleContext* ctx, int side, int slot, int which_key) {
    auto& storage = ctx->seerRobot[side].elfPets[slot].soulmark_storage;
    auto it = storage.find(which_key);
    return it == storage.end() ? 0 : any_int_or(it->second);
}

void set_layers(BattleContext* ctx, int side, int slot, int mingqi, int hunluo) {
    auto& storage = ctx->seerRobot[side].elfPets[slot].soulmark_storage;
    storage[kMingqiKey] = mingqi;
    storage[kHunluoKey] = hunluo;
}

bool sleep_landed(BattleContext* ctx, int foe_side, int actor, ApplyAnomalyResult r) {
    (void)ctx;
    (void)actor;
    return anomaly_triggered(r);
}

// 施加睡眠（正常通道）并返回是否落上。
bool try_sleep(BattleContext* ctx, int foe_side, int actor) {
    if (!g_core || !g_core->apply_anomaly) {
        return false;
    }
    const ApplyAnomalyResult r = g_core->apply_anomaly(
        ctx, foe_side, static_cast<int>(AbnormalStatusId::Sleep),
        /*duration_rounds=*/2, actor);
    return sleep_landed(ctx, foe_side, actor, r);
}

EffectResult soulmark_4599_power_gate(BattleContext* ctx, const EffectArgs& args);  // 前置声明：arm 镜像注册用

// ── ① 战斗开始 arm（ROSTER，幂等）：层数 2/2 + 死亡 watcher + 补偿盔 BLOCK 条目 ──
EffectResult soulmark_4599_arm(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    const int slot = ctx->find_pet_with_soulmark(owner, kLingchaoMarkId);
    if (slot < 0) {
        return EffectResult::kOk;
    }
    auto& host_storage = ctx->seerRobot[owner].elfPets[slot].soulmark_storage;
    if (!host_storage.count(kMingqiKey)) {
        set_layers(ctx, owner, slot, /*mingqi=*/2, /*hunluo=*/2);
    }

    const int guard = kArmGuardKey + owner;
    if (ctx->plugin_storage.count(guard)) {
        return EffectResult::kOk;
    }
    ctx->plugin_storage[guard] = true;

    // ② 镜像注册：命中前时点只跑 **mover 自己侧**的桶（FIRST/SECOND_BEFORE_SKILL_HIT
    //    的 handler 只 execute mover 桶）——命起分支在对手出手流程内，必须把 gate 节点
    //    也挂进对手侧桶才能在其命中前判定。TEAM + args 守卫（on_stage 门）保证
    //    生命周期仍锚在灵巢本人在场。
    {
        const int foe = 1 - owner;
        auto make_gate = [&](State st) {
            Effect wrapper(kLingchaoMarkId * 100 + 90, 0, foe, /*left_round=*/-1,
                           EffectArgs(std::vector<int>{owner, foe, slot}),
                           &soulmark_4599_power_gate);
            auto ce = std::make_unique<ContinuousEffect>(
                wrapper, st, foe, /*duration=*/-1, ctx->roundCount);
            ce->source_id_ = kLingchaoMarkId;
            ce->scope_ = EffectScope::TEAM;   // 锚在对手 epoch 会错清；守卫在载荷里
            ce->once_ = false;
            ctx->register_soulmark_effect(st, foe, std::move(ce));
        };
        make_gate(State::BATTLE_FIRST_BEFORE_SKILL_HIT);
        make_gate(State::BATTLE_SECOND_BEFORE_SKILL_HIT);
    }

    // 阵亡丢标记（idx=389 #1）+ 死亡路径异常快照（清异常前，比回合末采样精确）。
    ctx->event_center_.register_watcher(
        EventType::EVENT_DEATH, owner, ctx->roundCount,
        /*duration_rounds=*/0, /*once=*/false,
        [](BattleContext* wctx, const BattleEvent& ev) {
            if (!wctx || ev.target < 0 || ev.target > 1) {
                return;
            }
            const int side = ev.target;
            const int slot = wctx->find_mark_in_roster(side, kLingchaoMarkId);
            if (slot < 0 || (ev.slot >= 0 && ev.slot != wctx->on_stage[side])) return;
            {
                std::vector<int> ids;
                for (int id = 0; id <= kOfficialAbnormalStatusMaxId; ++id) {
                    if (g_core && g_core->has_active_anomaly
                        && g_core->has_active_anomaly(wctx, side, id)) {
                        ids.push_back(id);
                    }
                }
                wctx->plugin_storage[kLastAnomaliesKey + side] = ids;
            }
        },
        WatcherScope::TEAM);

    // ② 命起补偿盔：当回合免疫威力 < 阈值 的攻击（BLOCK 阶段条目，面板威力判）。
    return EffectResult::kOk;
}

// 镜像节点挂在攻击方，宿主自己的节点只在行动后运行。两边都带灵巢也不会混用层数。
EffectResult soulmark_4599_power_gate(BattleContext* c,const EffectArgs& a) {
    const int s=resolve_owner_from_args(c,a), slot=resolve_subject_slot_from_args(a);
    if(s<0 || s>1 || slot<0 || c->on_stage[s]!=slot || c->getPet(s).hp<=0)
        return EffectResult::kOk;
    const int t=1-s;
    const bool defend=c->currentState==State::BATTLE_FIRST_BEFORE_SKILL_HIT ||
                      c->currentState==State::BATTLE_SECOND_BEFORE_SKILL_HIT;
    const int mover=defend?t:s, index=c->roundChoice[mover][1];
    if(index<0 || index>=5 || c->roundChoice[mover][0]!=1 ||
       (!defend && !c->ws.skill_used[s]))return EffectResult::kOk;
    const auto& move=c->getPet(mover).skills[index];
    const int mq=get_layers(c,s,slot,kMingqiKey),hl=get_layers(c,s,slot,kHunluoKey);
    const int layers=defend?mq:hl;
    if(move.type==SkillType::Attribute || layers<=0 || move.power>layers*kThresholdPerLayer)
        return EffectResult::kOk;
    const int next=mq+(defend?-1:1);
    set_layers(c,s,slot,next,kLayerSum-next);
    if(c->getPet(t).hp<=0 || try_sleep(c,t,s))return EffectResult::kOk;
    if(defend){
        c->rule_center_.grant_seal(s,slot,kLingchaoMarkId,t,SealKind::SEAL_ATTACK,
            0,1,true,EffectScope::ON_STAGE,nullptr,c->round_effect_valid_id[s],false,c->roundCount);
    }else{
        g_core->deal_pink_damage(c,t,resolve_pet_max_hp(c->getPet(t))/3,DamageKind::PERCENT_VALUE,s);
    }
    return EffectResult::kOk;
}

EffectResult soulmark_4599_enter_immunity(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    const int self_slot = resolve_subject_slot_from_args(args);
    if (owner < 0 || owner > 1 || self_slot < 0 || ctx->on_stage[owner] != self_slot) {
        return EffectResult::kOk;
    }
    auto it = ctx->plugin_storage.find(kLastAnomaliesKey + owner);
    if (it == ctx->plugin_storage.end()) {
        return EffectResult::kOk;   // 上只精灵没带异常下场（或本局首只）
    }
    const auto ids = std::any_cast<std::vector<int>>(it->second);
    if (ids.empty()) {
        return EffectResult::kOk;
    }
    uint64_t mask = 0;
    for (const int id : ids) {
        if (id >= 0 && id <= kOfficialAbnormalStatusMaxId) {
            mask |= (1ULL << id);
        }
    }
    if (static_cast<int>(ids.size()) >= 4) {
        mask = ~0ULL;   // 异常数达到 4 → 改为所有异常状态
    }
    ctx->grant_immunity(owner, ImmunityType::ANOMALY, coverage_all(), mask,
                        /*duration_rounds=*/2, /*source_id=*/kLingchaoMarkId,
                        /*soul_immunity=*/false, EffectScope::ON_STAGE, /*counts=*/0,
                        /*source_effect_id=*/kLingchaoMarkId);
    return EffectResult::kOk;
}

// ── ① 回合末采样（ROSTER）：己方在场宠的异常快照（主动切换路径的"下场时"近似）──
EffectResult soulmark_4599_sample_anomalies(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    std::vector<int> ids;
    for (int id = 0; id <= kOfficialAbnormalStatusMaxId; ++id) {
        if (g_core && g_core->has_active_anomaly
            && g_core->has_active_anomaly(ctx, owner, id)) {
            ids.push_back(id);
        }
    }
    ctx->plugin_storage[kLastAnomaliesKey + owner] = ids;
    return EffectResult::kOk;
}

// ── ③ 未击败三分支（对手未死亡才结算，idx=389 #4）──
EffectResult soulmark_4599_not_defeat(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    const int self_slot = resolve_subject_slot_from_args(args);
    if (owner < 0 || owner > 1 || self_slot < 0 || ctx->on_stage[owner] != self_slot) {
        return EffectResult::kOk;
    }
    if (find_defeated_foe_slot(ctx, owner) >= 0) {
        return EffectResult::kOk;   // 击败了 → 走 ④ 转移
    }
    const int foe = 1 - owner;
    if (ctx->seerRobot[foe].elfPets[ctx->on_stage[foe]].hp <= 0) {
        return EffectResult::kOk;   // 对手已死亡 → 未击败分支不结算
    }
    const int mingqi = get_layers(ctx, owner, self_slot, kMingqiKey);
    const int hunluo = get_layers(ctx, owner, self_slot, kHunluoKey);
    if (mingqi >= hunluo && g_core && g_core->heal_amount) {
        const int max_hp = resolve_pet_max_hp(ctx->seerRobot[owner].elfPets[self_slot]);
        g_core->heal_amount(ctx, owner, max_hp / 4);
    }
    if (hunluo >= mingqi) {
        g_core->pp_restore(ctx,owner,1,false);
    }
    if (mingqi == hunluo) {
        // 己方免疫下次受到的异常状态（次数型次免，命中一次消费）。
        // ⚠️ source_effect_id 与出战免疫票（4599）区分——覆盖键含 subtype(同为 ANOMALY)，
        //    撞键会互相覆盖（次免 counts=1 vs 出战免疫窗口票是两笔并存的账）。
        ctx->grant_immunity(owner, ImmunityType::ANOMALY, coverage_all(), /*anomaly_mask=*/0,
                            /*duration_rounds=*/0, /*source_id=*/45990001,
                            /*soul_immunity=*/false, EffectScope::TEAM, /*counts=*/1,
                            /*source_effect_id=*/45990001);
    }
    return EffectResult::kOk;
}

// ── ④ 击败转移（对手下一只出战精灵）────────────────────────────
EffectResult soulmark_4599_defeat_transfer(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    const int subject_slot = resolve_subject_slot_from_args(args);
    if (owner < 0 || owner > 1 || subject_slot < 0) {
        return EffectResult::kOk;
    }
    if (ctx->is_vanished(owner, subject_slot)) {
        return EffectResult::kOk;
    }
    const int foe_slot = find_defeated_foe_slot(ctx, owner);
    if (foe_slot < 0) {
        return EffectResult::kOk;
    }
    const int foe = 1 - owner;

    DefeatTransfer pending;
    for (int id = 0; id <= kOfficialAbnormalStatusMaxId; ++id) {
        if (!g_core || !g_core->has_active_anomaly(ctx, foe, id)) {
            continue;
        }
        const int remain = g_core->get_abnormal_status_end_round(ctx, foe, id) - ctx->roundCount;
        if (remain < 1) {
            continue;   // 检测靠后：1 回合族（腐蚀麻痹等）吃不到击杀转移（idx=389 #5）
        }
        pending.anomalies.emplace_back(id, remain);
    }
    for (int stat = 0; stat < BattleContext::kAbilityLevelSlotCount; ++stat) {
        const int lv = ctx->ability_level(foe, stat);
        if (lv < 0) {
            pending.drops.emplace_back(stat, lv);
        }
    }

    // 挂账（重复击败覆盖：官方语义是"下只出战精灵"接最新一笔）。
    ctx->plugin_storage[kTransferPendingBase + foe] = pending;

    // 一次性登场 watcher：只挂一次（旗防重；转移完成后旗随手清）。
    const int flag_key = kTransferWatchBase + foe;
    if (!ctx->plugin_storage.count(flag_key)) {
        ctx->plugin_storage[flag_key] = true;
        ctx->event_center_.register_watcher(
            EventType::EVENT_ENTER_STAGE, foe, ctx->roundCount,
            /*duration_rounds=*/0, /*once=*/false,
            [foe](BattleContext* wctx, const BattleEvent& ev) {
                if(ev.actor!=foe)return;
                if (!wctx) {
                    return;
                }
                // EVENT_ENTER_STAGE：ev.actor = 登场方（perform_switch 统一 emit，
                // drain 时新宠已完全就位）。只接对手那侧的登场。
                const int foe_side = ev.actor;
                if (foe_side < 0 || foe_side > 1) {
                    return;
                }
                const int pend_key = kTransferPendingBase + foe_side;
                auto it = wctx->plugin_storage.find(pend_key);
                if (it == wctx->plugin_storage.end()) {
                    return;
                }
                DefeatTransfer pending = std::any_cast<DefeatTransfer&>(it->second);
                wctx->plugin_storage.erase(it);


                if (!g_core) {
                    return;
                }
                for (const auto& [status_id, rounds] : pending.anomalies) {
                    // 裸施加：免控/抗性/弹控/转化全穿（转移不属于赋予，idx=389 #5）。
                    g_core->apply_anomaly_raw(wctx, foe_side, status_id, rounds,
                                              /*actor=*/1 - foe_side);
                }
                for (const auto& [stat, lv] : pending.drops) {
                    g_core->stat_change(wctx, foe_side, stat, lv);   // lv<0：直接落到负值（不查免弱）
                }
            },
            WatcherScope::TEAM);
    }
    return EffectResult::kOk;
}

}  // namespace

SOUL_PROGRAM(kLingchaoMarkId,
             {SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, &soulmark_4599_arm,
                              /*once=*/false, /*early=*/false, SoulScope::ROSTER),
              SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, &soulmark_4599_enter_immunity,
                              /*once=*/false, /*early=*/false, SoulScope::STAGE),
              SoulMarkNodeRef(State::BATTLE_ROUND_END, &soulmark_4599_sample_anomalies,
                              /*once=*/false, /*early=*/false, SoulScope::ROSTER),
              SoulMarkNodeRef(State::BATTLE_FIRST_AFTER_ACTION, &soulmark_4599_power_gate,
                              /*once=*/false, /*early=*/false, SoulScope::STAGE),
              SoulMarkNodeRef(State::BATTLE_SECOND_AFTER_ACTION, &soulmark_4599_power_gate,
                              /*once=*/false, /*early=*/false, SoulScope::STAGE),
              SoulMarkNodeRef(State::BATTLE_OPPONENT_DEFEAT_STATUS, &soulmark_4599_not_defeat,
                              /*once=*/false, /*early=*/false, SoulScope::STAGE),
              SoulMarkNodeRef(State::BATTLE_OPPONENT_DEFEAT_STATUS, &soulmark_4599_defeat_transfer,
                              /*once=*/false, /*early=*/false, SoulScope::STAGE)});
