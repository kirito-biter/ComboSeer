// effect_info 2242/668 选择时判定，2243 以耗尽体力为触发点。见 docs/add-02.md
#include "add02_common.h"
namespace {
using namespace add02;
R pp_priority(C *c, A a) {
    int s = a.int_args[0], j = c->roundChoice[s][1];
    if (j >= 0 && j < 5) {
        auto &k = c->getPet(s).skills[j];
        if (k.pp < k.maxPP) ++c->ws.preemptive_level[s];
    }
    return ok;
}
R boost_priority(C *c, A a) {
    int s = a.int_args[0];
    if (has(c, 1 - s)) ++c->ws.preemptive_level[s];
    return ok;
}
R rebirth(C *c, A a) {
    int s = a.int_args[0];
    if (!acting_side_is_first(c)) return ok;
    c->getPet(s).on_stage_storage[224300] = 1;
    DeathInterceptor revive;
    revive.source_effect_id = 2243;
    revive.owner = s;
    revive.sees_hp_consume = true;
    revive.fn = [s](C *b, int side, int slot, int, DefeatCause) {
        if (side != s || slot != b->on_stage[s]) return false;
        auto &p = b->getPet(s);
        if (!any_int_or(p.on_stage_storage[224300])) return false;
        p.on_stage_storage.erase(224300);
        // 2243「重生」，术语七：重置体力和 PP，不走治疗。
        p.hp = p.numericalBase.arr[5];
        for (int i = 0; i < 5; ++i) g_core->pp_restore_slot(b, side, slot, i);
        return true;
    };
    g_core->register_death_interceptor(c, revive);
    return ok;
}
} // namespace
SKILL_EFFECT(2242, pp_priority)
SKILL_EFFECT(668, boost_priority)
SKILL_EFFECT(2243, rebirth)
