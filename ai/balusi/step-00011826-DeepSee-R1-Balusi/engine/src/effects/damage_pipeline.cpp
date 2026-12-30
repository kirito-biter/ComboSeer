#include <algorithm>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <effects/damage_pipeline.h>
#include <effects/add11_anomaly.h>

#include <entities/elf-pet.h>
#include <fsm/battleContext.h>

void DamagePipeline::run(BattleContext* ctx, int attacker, int defender, uint32_t phase_mask) {
    if (!ctx) {
        return;
    }
    for (DamagePhase phase : kOrder) {
        if ((phase_mask & phase_bit(phase)) == 0) {
            continue;   // 该阶段被排除（属性伤害只跑子集，见头文件说明）
        }
        // 时点一览 §5.1 第18步。仅完整攻击路径，属性伤害、额外行动不吃封攻击。
        // 无相谛等强制断回合可提前撤销封攻，故在此处查仍然有效的票。
        // 臣服和1867只令红伤归零。后续克制可改写，四泪则不能穿过这一层。
        if (phase == DamagePhase::COUNTER_REWRITE && phase_mask == kAllPhases &&
            (ctx->rule_center_.is_attack_nullified(attacker, ctx->roundCount) ||
             ctx->rule_center_.has_carrier(attacker, 1867, ctx->roundCount) ||
             add11::anomaly_effect(ctx, attacker, static_cast<int>(AbnormalStatusId::Submission)))) {
            ctx->resolvedDamage.final = 0;
        }
        // 通用增伤加法计算（官方 L352）：各条的百分点相加后，对进入本阶段时的值只取整一次。
        // 回调照常改 final，并把百分点记进 addPct；没记百分点的改动按差额计。
        const bool additive = phase == DamagePhase::AMP;
        DamageSnapshot& damage = ctx->resolvedDamage;
        const int64_t amp_base = damage.final;
        if (phase == DamagePhase::REDUCE_PCT) {
            damage.begin_reduction();
        }
        int64_t amp_pct = 0;
        int64_t amp_flat = 0;
        // 攻击方先结算，防御方后结算（顺序可随游戏知识调整）
        const int owners[2] = {attacker, defender};
        for (int owner : owners) {
            ElfPet& pet = ctx->getPet(owner);
            auto& list = buckets_[static_cast<int>(phase)][owner];
            for (auto& effect : list) {
                // 切换作废的条目跳过（惰性；真正的移除在下次 register_effect 压实）。
                if (!effect.team && effect.valid_id != ctx->pipeline_valid_id[owner]) {
                    continue;
                }
                const int cat_bit = 1 << static_cast<int>(effect.category);
                // 四泪屏蔽防守方的挡伤、反弹检测。攻击方的主动克制和判伤附加不受影响。
                const bool offensive_detection = owner == attacker && effect.category == DamageEffectCategory::DETECT;
                if (!offensive_detection && (pet.damage_suppress_mask & cat_bit)) {
                    continue;  // 该类别被抑制（如沧岚"挡伤失效"跳过对方的挡伤/检测）
                }
                if (!effect.fn) {
                    continue;
                }
                if (!additive) {
                    effect.fn(ctx, owner);
                    continue;
                }
                const int64_t before = damage.final;
                const int64_t pct_before = damage.addPct;
                effect.fn(ctx, owner);
                const int64_t own_pct = damage.addPct - pct_before;
                if (own_pct == 0 && damage.final == before) {
                    continue;
                }
                if (damage.final != before) {
                    amp_flat += damage.final - before * (100 + own_pct) / 100;
                }
                amp_pct += own_pct;
                const int64_t total =
                    amp_base * std::max<int64_t>(0, 100 + amp_pct) / 100 + amp_flat;
                if (total > std::numeric_limits<int>::max()) {
                    throw std::overflow_error("通用增伤相加后超出 int 范围");
                }
                damage.final = static_cast<int>(std::max<int64_t>(0, total));
            }
        }
    }
}
