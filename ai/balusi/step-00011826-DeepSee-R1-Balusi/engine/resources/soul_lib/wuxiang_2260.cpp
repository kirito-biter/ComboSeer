// 多时点程序族（无为觉者 2260：能力减半 + PP 信号 + 万相乖离）
//
// （2026-09-17 从 lib_1.cpp 按家族拆分；代码零改动，行为由全量场景回归守护。）
#include "common.h"

namespace {

// 能力减半（2026-09-19 迁入战前补丁·修改段）：原挂在 ENTER_EXIT_STAGE 桶（STAGE
// 作用域）会在**切上场时**用中途面板重跑——与官方"战斗开始时"文本不符。现在由
// init_battle 的 STAT_MODIFY 扫描执行：战斗开始一次性落笔（场下首发也减半、切换
// 不重跑），且读到的是修改段里先执行补丁的结果（"比游戏后面板"族）。
constexpr int kSixStatsInitialized = 2260019;
void soulmark_2260_stat_half_patch(BattleContext* ctx, int side, int slot) {
    if (!ctx || side < 0 || side > 1 || slot < 0 || slot >= 6) {
        return;
    }
    // "所有能力值变为所有能力值之和的一半"：六项能力(含HP)均置为 总和/2。
    // 字面解释；若按"五项不含HP"或"各自减半"理解，改这里即可。
    ElfPet& pet = ctx->seerRobot[side].elfPets[slot];
    long long sum = 0;
    for (int i = 0; i <= static_cast<int>(NumericalPropertyIndex::HP); ++i) {
        sum += pet.numericalProperties[static_cast<NumericalPropertyIndex>(i)];
    }
    const int half = static_cast<int>(sum / 2);
    // effectIcon 1862：战前改写六维。hp 引用工作面板，上限则单独存于基线；
    // 两者同步采用新体力，否则零种族值的觉者会带着正体力和零上限开战。
    pet.soulmark_storage[kSixStatsInitialized] = true;
    pet.numericalBase[NumericalPropertyIndex::HP] = half;
    for (int i = 0; i <= static_cast<int>(NumericalPropertyIndex::HP); ++i) {
        pet.numericalProperties[static_cast<NumericalPropertyIndex>(i)] = half;
    }
}

void arm_invalid_use_watcher(BattleContext* ctx, int owner);

// 2260 无为 2190[5]。只保存未用技能时公开的条件，不假定未公开的技能存在。
// 若下一轮首次看到百法拜，补算上一轮已满足的断回合及 PP 消耗。
constexpr int kPendingBreak = 2260020;
EffectResult remember_unseen(BattleContext* c,const EffectArgs& a) {
    int s=resolve_owner_from_args(c,a);
    auto& p=c->getPet(s);
    if (p.soulMark.id!=2260 || p.hp<=0 ||
        c->skill_use_seq[s]>c->ws.skill_use_seq_round_start[s] ||
        std::ranges::none_of(c->ability_levels[1-s],[](int v){return v>0;})) return EffectResult::kOk;
    bool hidden=false;
    for(const auto& m:p.skills) {
        hidden |= m.id<=0;
        if (m.id==28781) return EffectResult::kOk;
    }
    if(hidden)p.on_stage_storage[kPendingBreak]=c->roundCount+1;
    return EffectResult::kOk;
}
EffectResult confirm_unseen(BattleContext* c,const EffectArgs& a) {
    int s=resolve_owner_from_args(c,a);
    auto& p=c->getPet(s);
    auto it=p.on_stage_storage.find(kPendingBreak);
    if(it==p.on_stage_storage.end())return EffectResult::kOk;
    int round=any_int_or(it->second);
    p.on_stage_storage.erase(it);
    if(round==c->roundCount)for(auto& m:p.skills)if(m.id==28781 && m.pp>0) {
        m.pp=0;
        g_core->break_round_effects(c,1-s);
    }
    return EffectResult::kOk;
}

// ROUND_START 信号节点：不受PP限制 + PP=0 强制 + PP反转（② 常驻修饰，每回合重断言）。
EffectResult soulmark_2260_pp_signals(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    arm_invalid_use_watcher(ctx, owner);      // early 节点：从后台换上场也能挂到
    ctx->force_execute_on_pp0[owner] = true;  // PP=0 技能必定命中+强制执行
    ctx->ignore_pp[owner] = true;             // PP=0 技能仍可选
    ctx->pp_reverse[owner] = true;            // 使用后 PP 反转（当前与已损失互换）
    return EffectResult::kOk;
}

// 万相乖离进度（**战斗级**，随切换保留；新战斗是新 ctx，天然归零）。
//
// 计数口径（用户 2026-09-18 口径）：
//   · **先逐条判定再计数**——本次技能注册时，准入门按**当前**进度放行；
//     万相乖离节点（ON_SKILL_HIT）随后才 `progress + 1`。
//   · 放行判据 `unit_index < progress`：progress = 已永久取消的条数。原文“使用后触发
//     万相乖离”，本次使用不享受刚触发的取消，第 k 次使用时放行前 k-1 条。
//   · 上限 = 第五技能里**带条件**的单元数（无相谛实测 6 条：179/700/1083/1257/1248/456）
//     → 用满 6 次后，**第 7 次使用**才全部无条件（含 456"体力不足 300 直接秒杀"）。
//   · **击败对手才清零**；对手靠魂印在效果秒杀之后回血活下来 → 无 EVENT_DEATH →
//     进度保持（可一直累积到上限）且随切换保留——犀牛那类可以一直硬吃无相谛。
//
// ⚠️ 为什么进度不写进技能对象：早期实现是直接把解析单元的 condition 改成 None，
//   毛病有二——① 进度被持久写进 `Skills`（core 对象被插件改写，同一批 pet 打第二局会把
//   进度带过去；历史实测"给 Skills 加成员"还会引出依赖布局的 UB）；② 想重置就得另存一份
//   原值台账，两份状态必须同步。现在技能对象**只读**，进度就是下面这个整数，重置 = 归零。
struct WanxiangState {
    int cancel_progress = 0;  // 已永久取消的条件条数（= 准入门放行的条数）
    int power_boost = 0;      // 已累积的威力提升（击败重置时回落）
};

constexpr int kFifthSkillSlot = 4;          // 第五技能槽（万相乖离的对象）
constexpr int kActionSelectSkill = 1;       // roundChoice[owner][0] 的 SELECT_SKILL

WanxiangState& wanxiang_state(BattleContext* ctx, int owner) {
    // plugin_storage 是**战斗级** map（键由插件自约定）：随 ctx 销毁 → 不带进下一局。
    const int key = 2260 * 100 + owner;
    auto& storage = ctx->plugin_storage;
    auto it = storage.find(key);
    if (it == storage.end()) {
        it = storage.emplace(key, WanxiangState{}).first;
    }
    return std::any_cast<WanxiangState&>(it->second);
}

// 第五技能里"带条件"的单元数 = 进度上限（无条件的单元本来就不需要取消）。
int wanxiang_conditional_units(const Skills& skill) {
    int n = 0;
    for (const EffectUnit& unit : skill.parsed_units()) {
        if (unit.condition != UnitCondition::None) {
            ++n;
        }
    }
    return n;
}

// ── 单元准入门（注册期；core 在注册每个条件单元前询问）──
// 只对**觉者本人的第五技能**生效。返回 true = 该单元按"已永久无条件"注册
// （core 换成跳过条件的执行器，技能对象不动）。
bool soulmark_2260_unit_admission(BattleContext* ctx, int owner, int /*skill_id*/,
                                 int unit_index, int condition) {
    if (!ctx || owner < 0 || owner > 1) {
        return false;
    }
    if (ctx->roundChoice[owner][0] != kActionSelectSkill
        || ctx->roundChoice[owner][1] != kFifthSkillSlot) {
        return false;   // 本次执行的不是第五技能 → 万相乖离进度不适用
    }
    const int host = ctx->find_pet_with_soulmark(owner, 2260);
    if (host < 0 || ctx->on_stage[owner] != host) {
        return false;   // 觉者本人不在场（后台/阵亡）：万相乖离不提供给队友的第五技能
    }
    // 无为觉者篇实机表第 238 行。首层还没取消时，179 比的是技能与使用者的系别。
    // 保留原来的六个条件单元，避免提前解锁下一层的降 PP。
    if (condition == static_cast<int>(UnitCondition::SameElement)) {
        const auto& element = ctx->getPet(owner).skills[kFifthSkillSlot].element;
        const auto& actor = ctx->ws.view_elementalAttributes[owner];
        if (element[1] == 0 ? (actor[0] == element[0] || actor[1] == element[0])
                            : (actor[0] == element[0] && actor[1] == element[1]))
            return true;
    }
    return unit_index < wanxiang_state(ctx, owner).cancel_progress;
}

// PP≠0：解除所处异常状态 + 免疫下次受到的异常状态（次数 1、不限回合，挡住一次就用掉，
// 下场清；同来源重复授予只刷新回 1 次，不累加）。
void clear_and_guard_anomaly(BattleContext* ctx, int owner) {
    // 无为觉者篇 S3-1 的偏差说明：常规解除不能清掉附属类（如超频）。
    std::array<int,kOfficialAbnormalStatusSlotCount> removable{};
    int count=0;
    for(int id=0;id<kOfficialAbnormalStatusSlotCount;++id) {
        if(!is_subsidiary_abnormal_status(static_cast<AbnormalStatusId>(id)) &&
           g_core->has_active_anomaly(ctx,owner,id))removable[count++]=id;
    }
    if(count)g_core->cure_anomalies(ctx,owner,removable.data(),count);
    ctx->grant_immunity(owner, ImmunityType::ANOMALY, coverage_all(), /*anomaly_mask=*/0,
                        /*duration_rounds=*/0, /*source_id=*/2260, /*soul_immunity=*/false,
                        EffectScope::ON_STAGE, /*counts=*/1, /*source_effect_id=*/2260);
}

// 原文“使用PP值不为0的技能时”：未命中、被挡、被封属也是使用了，而命中桶此时不跑，
// 由 EVENT_SKILL_INVALID 补上；被控没能出手的不发该事件。
void arm_invalid_use_watcher(BattleContext* ctx, int owner) {
    const int key = 2260 * 1000 + 10 + owner;
    if (!ctx->plugin_storage.emplace(key, true).second) {
        return;
    }
    ctx->event_center_.register_watcher(
        EventType::EVENT_SKILL_INVALID, owner, ctx->roundCount, /*duration_rounds=*/0,
        /*once=*/false,
        [owner](BattleContext* c, const BattleEvent& ev) {
            if (!c || ev.actor != owner || c->roundChoice[owner][0] != kActionSelectSkill) {
                return;
            }
            const int host = c->find_pet_with_soulmark(owner, 2260);
            const int idx = c->roundChoice[owner][1];
            if (host < 0 || c->on_stage[owner] != host || idx < 0 || idx >= 5
                || c->getPet(owner).skills[idx].pp == 0) {
                return;
            }
            clear_and_guard_anomaly(c, owner);
        },
        WatcherScope::TEAM);
}

// 技能命中时节点（③）：PP≠0 → 解异常+免疫下次异常；PP=0 → 触发万相乖离。
// 挂在 BATTLE_FIRST/SECOND_ON_SKILL_HIT，此时 skill_exec_result 已写入（非 SKILL_INVALID 才触发）。
EffectResult soulmark_2260_on_skill_hit(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    if (ctx->ws.skill_exec_result[owner] == SkillExecResult::SKILL_INVALID) {
        return EffectResult::kOk;  // miss/技能无效不结算
    }
    // 读取所用技能（SELECT_SKILL action = 1，技能索引在 roundChoice[owner][1]）
    if (ctx->roundChoice[owner][0] != kActionSelectSkill) {
        return EffectResult::kOk;
    }
    const int idx = ctx->roundChoice[owner][1];
    if (idx < 0 || idx >= 5) {  // skills 是 5 槽（0..4）
        return EffectResult::kOk;
    }
    const Skills& skill = ctx->getPet(owner).skills[idx];
    if (skill.pp == 0) {
        // PP=0：必定命中/强制执行已由 materialize_attack_credential 处理（见 skills.cpp 的
        // force_execute_on_pp0 注入点）；使用后触发万相乖离 → **进度 +1**。
        // ⚠️ 顺序：本次技能的条件单元**已经**在注册期按旧进度放行过了（准入门在
        //    resolve_skill_execution 里跑，本节点在 ON_SKILL_HIT 桶里跑，晚于注册），
        //    所以这里是"先逐条判定，再计数"。
        ElfPet& pet = ctx->getPet(owner);
        WanxiangState& wx = wanxiang_state(ctx, owner);
        //
        // #179 随后只加基础威力。先补回此前积累的变威力，本次使用仍从下次起算。
        auto& power = ctx->ws.skill_power_view[owner];
        if (idx == kFifthSkillSlot && skill.id == 37460 && wx.power_boost > 0 &&
            ctx->ws.attack_credential[owner].force_execute && power.value == 0 &&
            !ctx->ws.skill_effect_source[owner].active) {
            power += wx.power_boost;
        }
        const int cap = wanxiang_conditional_units(pet.skills[kFifthSkillSlot]);
        if (wx.cancel_progress < cap) {
            ++wx.cancel_progress;                     // 永久取消下一条（下次使用生效）
            wx.power_boost += 50;
            pet.skills[kFifthSkillSlot].power += 50;  // 威力提升（随 pet 保留；击败时回落）
        }
        return EffectResult::kOk;
    }
    clear_and_guard_anomaly(ctx, owner);
    return EffectResult::kOk;
}

// 启灵元神 1581 魂印 [神印]：对方主动切换登场挂层 → 登场首战斗阶段结束时按层数真伤
// （2026-09-21 对齐官方时点为两段式；实现见 qiling_1581.cpp）。
//
// 机制（数据库 effect_icon id=1246, effect_id=1581, pet_id=3986 启灵元神）：
//   "自身在出战背包时，对方所有精灵主动切换登场会附加 1 层神印，神印最多 3 层"
//     1 层 = **元神自己**最大体力 1/8 真伤；2 层 = 1/6；3 层 = 1/4
//     （2026-09-21 修正基数：旧注释误作"对方最大体力"——本魂印文本的「自身」一贯指
//      元神本人；场景 107 A/B 锁定。元神被消逝 → 前提"在出战背包"不成立 → 不挂层
//      不结算，一刀切口径）
//   伤害时点 = 「**登场首战斗阶段结束时**」（DB 1804/2050 同款措辞；引擎落点
//   BATTLE_ROUND_END = 官方"战斗阶段结束时"惯例）——切换登场当回合只挂层+置待结算位。
//   注：神印层数**不**在每次切完后清零——按用户"神印无法减少"语义持续累计。
//
// 架构（2026-09-21 对齐官方后为两段式；旧"单事件回调合并挂层+扣血"已废弃）：
//   - 战斗开始挂 OPERATION_ENTER_EXIT_STAGE（once=true, ROSTER）注册 EVENT_SWAP watcher（永久）
//   - 回调内：event.actor == 1-self（对方在切）→ 拿 event.actor 的"新上场"精灵
//     （handle_OperationChooseSkillMedicament 收到 CHOOSE_PET 时已同步完成 perform_switch：
//     on_stage 更新 + 旧宠清状态 + 新宠魂印激活 + ws 同步；所以 drain 时 getPet(actor) 即新精灵）
//     → stacks += 1（截断 ≤3）→ 置 damage_pending
//   - BATTLE_ROUND_END 节点：消费待结算位 → 按层数扣真伤（1/8/1/6/1/4 元神最大体力）
//   - emit 时点：操作选择时点（handle_OperationChooseSkillMedicament 收 CHOOSE_PET 时 emit），
//     drain 在 CHOOSE 桶跑完后派发，drain 触发的回调里直接扣血。
//   - 双方都带启灵元神：双方都注册一个 watcher；event.actor 互相对应 → 各管各的对手中切。
//
// 扣血走 **g_core->deal_true_damage 真伤原语**（2026-09-21 起）：直写 hp 会绕过
// 护盾/护罩、不发 EVENT_TAKE_DAMAGE、不走死亡结算（旧直写写法已废弃）。

// ── "自身击败对手后"节点（EVENT_DEATH watcher，TEAM 永久，arm 时注册一次）──
// 官方（effect_icon 1862 / effect_des 273）：万相乖离"自身击败对手后，重置万相乖离
// 并令对方全部阵亡精灵消逝"。
//   · "击败"归因 = ev.actor == 己方 && ev.target == 对方（死亡漏斗携带击杀方，
//     场景 071 D 组锁定该载荷契约）。**只有击败才重置**——对手靠犀牛式魂印在效果
//     秒杀之后回血活下来，就吃不到重置，进度照旧累积（用户 2026-09-17/18 口径）。
//   · 重置 = **进度清零**（`cancel_progress = 0`）+ 第五技能威力回落。清零后下一次
//     使用又从**第一条**条件开始取消（准入门按新进度放行）。
//     ⚠️ 不是"重置第五技能使用次数"：引擎里技能没有使用次数计数器，进度就是
//     "已取消条数"，取消按使用逐条推进。
//   · 进度存 `ctx->plugin_storage`（战斗级）→ 下场保留、跨切换保留、新战斗天然归零。
//   · 消逝："对方全部阵亡精灵"无限定词 → 含额外精灵（DeadScope 判别轴），走批量
//     原语 vanish_dead_spirits(count=0 不限, include_extra=true)。
EffectResult soulmark_2260_arm_defeat_watcher(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    // effect_icon 1862。后排首次公开时开局扫描并没有这只精灵。
    // 首次公开的上限是开局六项共同值。保留当前血量，下次登场不重复改写。
    auto& pet = ctx->getPet(owner);
    if (pet.soulMark.id == 2260 && !pet.soulmark_storage.count(kSixStatsInitialized)) {
        const int value = pet.numericalBase[NumericalPropertyIndex::HP];
        if (value > 0) {
            for (int i = 0; i < static_cast<int>(NumericalPropertyIndex::HP); ++i)
                pet.numericalProperties[static_cast<NumericalPropertyIndex>(i)] = value;
            pet.soulmark_storage[kSixStatsInitialized] = true;
        }
    }
    const int kArmFlagKey = 2260 * 1000 + owner;   // 按方区分：镜像对战双方各注册各的
    if (!ctx->plugin_storage.count(kArmFlagKey)) {
        ctx->plugin_storage.emplace(kArmFlagKey, true);
        ctx->event_center_.register_watcher(
            EventType::EVENT_DEATH, owner, ctx->roundCount, /*duration_rounds=*/0,
            /*once=*/false,
            [owner](BattleContext* c, const BattleEvent& ev) {
                if (!c || ev.type != EventType::EVENT_DEATH) {
                    return;
                }
                if (ev.actor != owner || ev.target != 1 - owner) {
                    return;   // 只认"自身击败对手"
                }
                const int holder = c->find_pet_with_soulmark(owner, 2260);
                if (holder < 0 || c->on_stage[owner] != holder) {
                    return;   // 觉者不在场（STAGE 语义子句）/已阵亡
                }
                ElfPet& pet = c->seerRobot[owner].elfPets[holder];
                WanxiangState& wx = wanxiang_state(c, owner);
                pet.skills[kFifthSkillSlot].power -= wx.power_boost;   // 威力回落
                wx.power_boost = 0;
                wx.cancel_progress = 0;                                // 进度清零（重置）
                if (g_core && g_core->vanish_dead_spirits) {
                    g_core->vanish_dead_spirits(c, 1 - owner, /*count=*/0, /*include_extra=*/true);
                }
            },
            WatcherScope::TEAM);
    }
    return EffectResult::kOk;
}

// ── 效果注册（静态自注册：dlopen 时进本 dylib 的表）──
    // 无为觉者 2260：程序模型（多时点）完整子句。节点：
    //   ① 能力减半（2026-09-19 迁入战前补丁·修改段 SOUL_PRE_BATTLE，见函数注释）
    //   ② 不受PP+PP=0强制+PP反转（ROUND_START 重断言 + early 早于首轮技能选择置位）
    //   ③ PP≠0 解异常+免疫 / PP=0 万相乖离（技能命中时 FIRST/SECOND）
    //   ④ 击败对手 → 重置万相乖离 + 对方全部阵亡精灵消逝（ENTER_EXIT_STAGE arm + watcher）
    SOUL_PROGRAM(2260, {
         SoulMarkNodeRef(State::BATTLE_ROUND_END, &remember_unseen, false, false),
         SoulMarkNodeRef(State::BATTLE_FIRST_MOVE_RIGHT, &confirm_unseen, false, false),
         SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE, &soulmark_2260_arm_defeat_watcher,
                         /*once=*/false, /*early=*/false),
         SoulMarkNodeRef(State::BATTLE_ROUND_START, &soulmark_2260_pp_signals,
                         /*once=*/false, /*early=*/true),
         SoulMarkNodeRef(State::BATTLE_FIRST_ON_SKILL_HIT, &soulmark_2260_on_skill_hit,
                         /*once=*/false, /*early=*/false),
         SoulMarkNodeRef(State::BATTLE_SECOND_ON_SKILL_HIT, &soulmark_2260_on_skill_hit,
                         /*once=*/false, /*early=*/false)});
    SOUL_PRE_BATTLE(2260, PreBattlePhase::STAT_MODIFY, soulmark_2260_stat_half_patch);

    // 单元准入门（全局一条）：万相乖离的"已取消条数"进度 → 注册期放行第五技能的条件单元。
    // 这是"进度型改写"的唯一落点；技能对象**不被改写**（见 WanxiangState 注释的来龙去脉）。
    UNIT_ADMISSION(soulmark_2260_unit_admission);

}  // namespace
