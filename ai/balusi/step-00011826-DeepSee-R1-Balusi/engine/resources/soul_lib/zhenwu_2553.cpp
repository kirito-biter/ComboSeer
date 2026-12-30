// 2553 原有驱逐重分类票。其余节点见 add20_xuan.h。
#include "add20_xuan.h"
#include "common.h"

namespace {

// 授票节点：OPERATION_ENTER_EXIT_STAGE（once=true，ROSTER——本体在背包即提供）。
// 票本身全局（"双方的"），"存活于出战背包"由 condition 现场判，节点只负责授予一次。
EffectResult zhenwu_2553_grant_reclass_ticket(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    // 前提门：持有者必须在出战背包（deploy 时点在场/场下都算——ROSTER 语义；阵亡不激活
    // 由引擎的激活门保证：handle_OperationEnterExitStage 激活扫描 hp<=0 跳过）。
    // condition 在每次查询时重判，覆盖阵亡/复活/消逝全生命周期。
    ctx->rule_center_.grant_leave_cause_reclass(
        owner,
        /*source_effect_id=*/2553,
        [owner](BattleContext* c, int, int, bool) -> bool {
            if (!c) {
                return false;
            }
            const int holder = c->find_mark_in_roster(owner, 2553);
            return holder >= 0 && c->seerRobot[owner].elfPets[holder].hp > 0;
        },
        EffectScope::TEAM);
    return EffectResult::kOk;
}

// ── 效果注册（静态自注册：dlopen 时进本 dylib 的表）──
    // 玄武 2553 子句②（成因改写半边）：OPERATION_ENTER_EXIT_STAGE（once，ROSTER）授
    // LEAVE_CAUSE_RECLASS 票；FSM 收包转化消费（battleFsm 查询桥，内核耦合清单登记点）。
    // ⚠️ scope 必须 ROSTER：官方前提「自身**存活于出战背包**」——玄武在场下照样改写
    // 双方的主动下场（1581 神印的 ROSTER 同判）。
    SOUL_PROGRAM(2553, {SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,
                                        &zhenwu_2553_grant_reclass_ticket,
                                        /*once=*/true, /*early=*/false, SoulScope::ROSTER),
        SOUL_NODE(State::OPERATION_ENTER_EXIT_STAGE, &add20_xuan::open,true,false,SoulScope::ROSTER),
        SOUL_NODE(State::BATTLE_ROUND_START, &add20_xuan::start,false,false,SoulScope::STAGE),
        SOUL_NODE(State::BATTLE_FIRST_BEFORE_SKILL_HIT, &add20_xuan::first,false,false,SoulScope::STAGE),
        SOUL_NODE(State::BATTLE_SECOND_AFTER_ACTION, &add20_xuan::second,false,false,SoulScope::STAGE,true)});

}  // namespace
