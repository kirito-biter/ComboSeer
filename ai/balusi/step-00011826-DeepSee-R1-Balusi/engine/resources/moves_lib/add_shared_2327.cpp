// effect_info 2327，无视提升成功后才吸取，按实际血线附加异常。见 docs/add-02.md
#include "add02_common.h"
namespace {
using namespace add02;
R pierce_boost(C *c, A a) {
    int s = a.int_args[0], t = 1 - s;
    c->ws.boost_pierced[t] = true;
    if (!has(c, t)) return ok;
    g_core->drain_hp(c, s, t, a.int_args[2]);
    if (c->getPet(s).hp < max_hp_of(c, s))
        g_core->apply_anomaly_checked(c, t, a.int_args[3], random_anomaly_duration(), s, 100,
                                      ChanceSource::Skill);
    return ok;
}
} // namespace
SKILL_EFFECT(2327, pierce_boost)
