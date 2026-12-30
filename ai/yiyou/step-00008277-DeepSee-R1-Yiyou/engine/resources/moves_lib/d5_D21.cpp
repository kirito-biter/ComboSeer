// D21 · 灵巢之主·索杰德尔 4599 第五技「往生虚冥叹 37088」缺失效果 1233、2108
//（夜跑 night-2，2026-09-28）
//
// 37088 链 = [797, 1233, 2108]、args [2, 20, 5, 40, 40, 1]：797=[2]（selection_seal.cpp
// 已接）、1233=[20, 5, 40]（本文件）、2108=[40, 1]（本文件）。
// 4399 图鉴（往生虚冥叹）："必中；消除对手回合类效果，消除成功{0}回合内对手无法通过
// 自身技能恢复体力；吸取对手最大体力的20%，每次使用增加5%，最高40%；交换命起、魂落的
// 层数，未击败对手自身每有1层命起下次攻击威力提升40点，每有1层魂落下次攻击先制+1"。
//
// 1233 "吸取对手最大体力的{0}%，每次使用增加{1}%，最高{2}%"：
//   - 递增档 = 2396 同款：uses 按当前精灵独立记录，吸取比例 = min(20+5×(uses-1), 40)
//     （首用 20%，每次+5%，40% 封顶）；量 = 对手 max_hp × pct/100；
//   - 吸取 = deal_pink_damage(PERCENT_VALUE) + heal_amount 等量回自（1249 同款）；
//     与攻击伤害无耦合 → SKILL_EFFECT 直发（无需桥）。
// 2108 "交换命起、魂落的层数，未击败对手自身每有1层命起下次攻击威力提升{0}点，
//   每有1层魂落下次攻击先制+{1}"：
//   - 层数走共享层 effects/lingchao_layers.h（与魂印侧同源，和恒 4）；SKILL_EFFECT 时
//     交换（lingchao_set_layers(魂落, 命起)）；
//   - 66B 见灵巢篇 S4、M1-3。先交换，行动后魂落判定，未击败时才读取最终层数。
//     下次攻击的先制和威力同属本次在场，真正用出时一起消耗。15113 覆盖再次登场。

#include <effects/hardness_bypass.h>
#include "common.h"
#include "../absorb.h"

#include "../lingchao_layers.h"

namespace {

constexpr int kLingchaoMarkId = 2193;            // 灵巢之主魂印（effect_icon.effect_id）
constexpr int k1233UsesKeyBase = 990123310;      // 1233 已用次数（owner 侧）
constexpr int kPower=990210810,kPrio=990210820;
STATE_DISPLAY(990210810,"往生下次攻击威力","int")
STATE_DISPLAY(990210820,"往生下次攻击先制","int")

// ── 1233 —— 吸取对手最大体力的{0}%，每次使用增加{1}%，最高{2}% ──
EffectResult effect_1233_ramp_drain(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !args.int_args || args.int_count < 5 || !g_core || !g_core->deal_pink_damage
        || !g_core->heal_amount) {
        return EffectResult::kOk;
    }
    const int owner = args.int_args[0];
    const int target = args.int_args[1];
    const int base = args.int_args[2];
    const int step = args.int_args[3];
    const int cap = args.int_args[4];
    if (owner < 0 || owner > 1 || target < 0 || target > 1 || base <= 0 || step <= 0
        || cap <= 0) {
        return EffectResult::kOk;
    }
    auto& counter = ctx->getPet(owner).on_stage_storage[k1233UsesKeyBase];
    const int uses = any_int_or(counter) + 1;
    counter = uses;
    const int pct = std::min(base + step * (uses - 1), cap);
    const int drain = max_hp_of(ctx, target) * pct / 100;
    if (drain <= 0) {
        return EffectResult::kOk;
    }
    (void)absorb_hp::take(ctx, owner, target, drain, DamageKind::PERCENT_VALUE);
    return EffectResult::kOk;
}

EffectResult consume(BattleContext* ctx,const EffectArgs& args){
    int s=args.int_args[0];
    auto& m=ctx->getPet(s).on_stage_storage;
    if(!m.count(kPower))return EffectResult::kOk;
    if(ctx->currentState==State::BATTLE_FIRST_MOVE_RIGHT){
        if(selected_skill_is_attack(ctx,s))ctx->ws.preemptive_level[s]+=any_int_or(m[kPrio]);
    }else if(executed_skill_is_attack(ctx,s)){
        if(ctx->currentState==State::BATTLE_FIRST_SKILL_EFFECT ||
           ctx->currentState==State::BATTLE_SECOND_SKILL_EFFECT){
            ctx->ws.skill_power_view[s]+=any_int_or(m[kPower]);
            // 灵巢篇 M1-3：本次变威力重算晚于坚硬。
            hardness_bypass::grant(ctx,s);
        }
        m.erase(kPower);
        m.erase(kPrio);
    }
    return EffectResult::kOk;
}
EffectResult arm(BattleContext* ctx,const EffectArgs& args){
    int s=args.int_args[0],slot=ctx->on_stage[s];
    if(ctx->getPet(1-s).hp<=0 || ctx->getPet(s).hp<=0)return EffectResult::kOk;
    auto& m=ctx->getPet(s).on_stage_storage;
    m[kPower]=lingchao_layers(ctx,s,slot,kLingchaoMingqiKey)*args.int_args[2];
    m[kPrio]=lingchao_layers(ctx,s,slot,kLingchaoHunluoKey)*args.int_args[3];
    // 不是“若干回合”窗口。换人时清本体的在场存储和相应的时点登记。
    for(auto st:{State::BATTLE_FIRST_MOVE_RIGHT,State::BATTLE_FIRST_SKILL_EFFECT,
                 State::BATTLE_SECOND_SKILL_EFFECT,State::BATTLE_FIRST_AFTER_ACTION,State::BATTLE_SECOND_AFTER_ACTION}){
        Effect e(2108,0,s,-1,EffectArgs(std::vector<int>{s,1-s}),consume);
        auto ce=std::make_unique<ContinuousEffect>(e,st,s,-1,ctx->roundCount);
        ce->scope_=EffectScope::ON_STAGE;
        ce->source_id_=2108;
        ctx->register_skill_effect(st,s,std::move(ce));
    }
    return EffectResult::kOk;
}
EffectResult effect_2108_swap_layers(BattleContext* ctx,const EffectArgs& args){
    EFFECT_ARG_GUARD(args.int_count>=4,2108,args,"power, priority");
    int s=args.int_args[0],slot=ctx->on_stage[s];
    if(ctx->getPet(s).soulMark.id!=kLingchaoMarkId)return EffectResult::kOk;
    lingchao_set_layers(ctx,s,slot,lingchao_layers(ctx,s,slot,kLingchaoHunluoKey),
                                  lingchao_layers(ctx,s,slot,kLingchaoMingqiKey));
    register_round_effect(ctx,State::BATTLE_OPPONENT_DEFEAT_STATUS,s,2108,1,
                          {s,1-s,args.int_args[2],args.int_args[3]},arm);
    return EffectResult::kOk;
}
}
SKILL_EFFECT(1233,effect_1233_ramp_drain)
SKILL_EFFECT(2108,effect_2108_swap_layers)
