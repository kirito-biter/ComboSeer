// effect_info 2329/2330/2332/2333/2337，见 docs/add-02.md
#include "add02_common.h"
#include "../add02_ancient.h"
namespace {
using namespace add02;
using namespace ancient;
R copy_levels(C *c, A a) {
    int s = a.int_args[0], delta = 0;
    auto &p = c->getPet(s);
    for (int i = 0; i < 6; i++) {
        int old = c->ability_level(s, i);
        int change = c->ability_level(1 - s, i) - old;
        if (change) g_core->stat_change(c, s, i, change);
        delta += c->ability_level(s, i) - old;
    }
    if (delta > 0)
        will(p);
    else
        awe(c, s, any_int_or(p.soulmark_storage[Will]));
    return ok;
}
R cleanse(C *c, A a) {
    int s = a.int_args[0], n = a.int_args[2];
    if (g_core->dispel_active_anomalies(c, s))
        c->rule_center_.grant_switch_lock(s, 2332, 1 - s, n,
                                          c->round_effect_start_round(s, n, EffectWindowKind::NextRounds));
    return ok;
}
R echo(C *c, A a) {
    int s = a.int_args[0], n = any_int_or(c->getPet(s).soulmark_storage[Previous]) * a.int_args[2] / 100;
    if (n > 0) g_core->deal_pink_damage(c, 1 - s, n, DamageKind::PERCENT_VALUE, s);
    return ok;
}
R random_status(C *c, A a) {
    int s = a.int_args[0];
    later(c, s, 2337, after(c),
          [](C *b, A p) {
              int i = p.int_args[0];
              if (b->resolvedDamage.attackerId == i && b->resolvedDamage.final > p.int_args[2]) {
                  auto pool = anomaly_pool_all();
                  for (int k : {19, 32, 44})
                      std::erase(pool, k);
                  g_core->attach_random_anomalies(b, 1 - i, pool, p.int_args[3], 100, i, ChanceSource::Skill);
              }
              return ok;
          },
          {s, 1 - s, a.int_args[2], a.int_args[3]});
    return ok;
}
R finish(C *c, A a) {
    int s = a.int_args[0];
    later(c, s, 2333, after(c),
          [](C *b, A p) {
              int i = p.int_args[0];
              auto &self = b->getPet(i);
              if (b->getPet(1 - i).hp > 0)
                  g_core->heal_amount(b, i, (max_hp_of(b, i) - self.hp) * p.int_args[3] / 100);
              else {
                  int n = p.int_args[4] * p.int_args[2];
                  if (n) g_core->raise_max_hp_flat(b, i, b->on_stage[i], n);
                  g_core->heal_amount(b, i, max_hp_of(b, i));
              }
              return ok;
          },
          {s, 1 - s, a.int_args[2], a.int_args[3], layers(c->getPet(1 - s))});
    return ok;
}
} // namespace
SKILL_EFFECT(2329, copy_levels)
SKILL_EFFECT(2332, cleanse)
SKILL_EFFECT(2330, echo)
SKILL_EFFECT(2337, random_status)
SKILL_EFFECT(2333, finish)
