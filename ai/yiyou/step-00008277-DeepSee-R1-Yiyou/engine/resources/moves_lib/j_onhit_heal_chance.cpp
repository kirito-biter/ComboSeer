// J 组 J157 · 受击响应族四 —— 724×10（2026-10-04，worktree ../agents/j157）
//
// 家族语义（effect_info 模板即权威）：
//   724（args_num=3）"{0}回合内受到攻击{1}%恢复1/{2}体力"
//     —— 溯洄 28882 [4,50,1]（50% 回满）、烈炎滚滚 36664 [4,100,3]（100% 回 1/3）
//        （纯链 cat2 攻击技=武装即打，红伤自供）。
//
// “受到攻击”按攻击技能命中，护盾全吸收也算。命中后等本次行动结算完再恢复。
// 切换、断回合、实际攻击方与后手顺延由 limited_skill 和在场版本约束。
// 动工前置三查（2026-10-04，工单行已核）：内核 grep 724 无硬编码 / battle_effects 无行 /
// moves_lib 并集无注册——真缺口。
// 场景回归：test/scenario/scenario_2480_onhit_heal_chance.cpp（号段 2480-2489）。

#include "limited_skill.h"

namespace {
constexpr int kPaid=7240001;

// ── 724 —— {0}回合内受到攻击{1}%恢复1/{2}体力 ──
// int_args = [owner, target, rounds, chance, denom]（args_num=3）。
EffectResult effect_724_onhit_chance_heal(BattleContext* ctx, const EffectArgs& args) {
    EFFECT_ARG_GUARD(ctx != nullptr, 724, args, "需要 ctx");
    EFFECT_ARG_GUARD(args.int_args != nullptr && args.int_count >= 5, 724, args,
                     "724 布局=[owner,target,回合,概率,分母]");
    const int self = args.int_args[0];
    const int rounds = args.int_args[2];
    const int chance = args.int_args[3];
    const int denom = args.int_args[4];
    EFFECT_ARG_GUARD(self >= 0 && self <= 1, 724, args, "需要 owner ∈ {0,1}");
    EFFECT_ARG_GUARD(rounds > 0 && chance > 0 && denom > 0, 724, args,
                     "需要 回合/概率/分母 > 0");
    // 有红伤时仍在扣血事件落地，不能推迟到行动后。同次攻击的护盾兜底不再重复掷骰。

    limited_skill::during(ctx,self,724,EventType::EVENT_TAKE_DAMAGE,rounds,
        [self,chance,denom](BattleContext* b,const BattleEvent& ev){
            if(ev.target!=self || ev.actor!=1-self || ev.damage_kind!=int(DamageKind::NORMAL)
                || ev.amount<=0 || b->getPet(self).hp<=0) return;
            auto& paid=b->getPet(self).on_stage_storage[kPaid];
            if(any_int_or(paid,-1)==b->skill_use_seq[ev.actor]) return;
            paid=b->skill_use_seq[ev.actor];
            if(roll_skill_percent(*b,724,0,self,self,chance))heal_max_hp_fraction(b,self,denom);
        });
    limited_skill::during(ctx,self,724,EventType::EVENT_HIT,rounds,
        [self,chance,denom](BattleContext* c,const BattleEvent& ev){
            if (ev.actor != 1-self || ev.target != self || !executed_skill_is_attack(c,ev.actor)) return;
            const State timing=c->is_second_mover(ev.actor) ? State::BATTLE_SECOND_AFTER_ACTION :
                                                               State::BATTLE_FIRST_AFTER_ACTION;
            Effect heal(724,0,ev.actor,0,EffectArgs(std::vector<int>{self,chance,denom,
                c->watcher_valid_id[self],c->round_effect_valid_id[self]}),
                [](BattleContext* b,const EffectArgs& a){
                    const int side=a.int_args[0];
                    if(any_int_or(b->getPet(side).on_stage_storage[kPaid],-1)!=b->skill_use_seq[1-side] &&
                       b->watcher_valid_id[side]==a.int_args[3] &&
                       b->round_effect_valid_id[side]==a.int_args[4] && b->getPet(side).hp>0 &&
                       roll_skill_percent(*b,724,0,side,side,a.int_args[1]))
                        heal_max_hp_fraction(b,side,a.int_args[2]);
                    return EffectResult::kOk;
                });
            auto once=std::make_unique<ContinuousEffect>(heal,timing,ev.actor,1,c->roundCount);
            once->once_=true;
            c->register_skill_effect(timing,ev.actor,std::move(once));
        });
    return EffectResult::kOk;
}

}  // namespace

SKILL_EFFECT(724, effect_724_onhit_chance_heal)
