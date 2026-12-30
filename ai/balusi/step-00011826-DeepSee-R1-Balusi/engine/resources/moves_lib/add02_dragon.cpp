// effect_info 2524/1294，先读取双攻，待红伤结算后再清等级。见 docs/add-02.md
#include "add02_common.h"
#include "../round_end_116A.h"
#include <primitives/add02_skill_heal.h>
namespace {
using namespace add02;
R borrow(C *c, A a) {
    int s = a.int_args[0], t = 1 - s;
    if (!has(c, t)) return ok;
    auto &v = c->ws.battle_attrs[t];
    int k = c->ws.skill_type_view[s];
    if (k < 0 || k > 1) return ok;
    int n = std::max(v.arr[0], v.arr[1]);
    c->ws.battle_attrs[s].arr[k] += n;
    later(c, s, 2524, after(c),
          [](C *b, A p) {
              b->ws.battle_attrs[p.int_args[0]].arr[p.int_args[2]] -= p.int_args[3];
              return ok;
          },
          {s, t, k, n});
    return ok;
}
R reset_both(C *c, A a) {
    int s = a.int_args[0], t = 1 - s, n = 0;
    for (int i : {s, t}) {
        n += g_core->clear_stat_boosts_as(c, i, s);
        n += g_core->clear_stat_drops(c, i);
        int shield = c->getPet(i).shield_bank_.total();
        if (shield) n += g_core->consume_shield(c, i, shield, nullptr);
    }
    // 推定：同句式，依据 1959／1297／1978 三场真服，本编号无直接样本
    if (!n) return ok;
    if (!g_core->attach_random_anomalies(c, t, anomaly_pool_all(), 2, 100, s, ChanceSource::Skill).landed)
        // 时点一览 §6 坦普瑞魂印时点：回合结束后①，早于回合数扣减。
        // 一次性补偿并非持续一回合的状态，不能被1187在出招后消除。
        before_countdown::enqueue(c, s, 1294, [](C* end, A args) {
            const int i = args.int_args[0];
            if (end->on_stage[i] != args.int_args[1]) return ok;
            skill_heal::Scope source(end, i);
            g_core->drain_hp(end, i, 1-i, 3);
            return ok;
        });
    return ok;
}
R reverse(C *c, A a) {
    int s = a.int_args[0];
    if (!executed_skill_is_attack(c, s)) return reset_both(c, a);
    // 本次攻击的一次性后缀不能算作可断的回合效果（神暮的 2336）。
    Effect fx(1294, 0, s, 0, EffectArgs(std::vector<int>{s, 1 - s}), reset_both);
    auto node = std::make_unique<ContinuousEffect>(fx, after(c), s, 1, c->roundCount);
    node->once_ = true;
    c->register_skill_effect(after(c), s, std::move(node));
    return ok;
}
} // namespace
SKILL_EFFECT(2524, borrow)
SKILL_EFFECT(1294, reverse)
