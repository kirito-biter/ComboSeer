// 2134 烛痕，反转未成功不补血与PP。技效时补满，行动结束时仍扣本招 1 点。场景11701。
#include "common.h"
static EffectResult reverseAndRecover(BattleContext *c, const EffectArgs &a) {
    int s = a.int_args[0];
    if (g_core->stat_boost_reversal(c, 1 - s) == StatReversalResult::REVERSED) {
        g_core->heal_amount(c, s, max_hp_of(c, s));
        for (int i = 0; i < 5; ++i)
            g_core->pp_restore_slot(c, s, c->on_stage[s], i);
    }
    return EffectResult::kOk;
}
SKILL_EFFECT(2134, reverseAndRecover)
