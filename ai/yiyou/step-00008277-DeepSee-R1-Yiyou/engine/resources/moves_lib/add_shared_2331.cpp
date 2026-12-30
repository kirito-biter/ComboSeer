// effect_info 2331，选择期先授穿盔，真正被穿时再断回合。见 docs/add-02.md
#include "add02_common.h"
namespace {
using namespace add02;
// 通用断回合保留纯查询免疫。穿过攻击免疫后，连同对手技能的限时免弱窗口一并撤销。
// 仅此招生效，不动魂免、队伍效果、次数型免疫或免断保护。
void dispel_after_piercing(C *c, int t) {
    auto result = g_core->break_round_effects(c, t);
    if (result == BreakResult::IMMUNE) return;
    std::vector<int> windows;
    for (auto &ticket : c->rule_center_.entries()) {
        if (ticket.category == RuleCategory::IMMUNE && ticket.target == t && !ticket.soul &&
            ticket.scope == EffectScope::ON_STAGE && ticket.is_round_type() && !ticket.breakable &&
            ticket.subtype == int(ImmunityType::STAT_DROP) && ticket.remaining_counts == 0 &&
            !c->rule_center_.is_expired(ticket, c->roundCount))
            windows.push_back(ticket.source_id);
    }
    for (int id : windows)
        c->revoke_immunity(t, id);
    if (!windows.empty() && result == BreakResult::NO_EFFECTS)
        c->event_center_.emit(BattleEvent{EventType::EVENT_BREAK, 1 - t, t});
}
R pierce(C *c, A a) {
    int s = a.int_args[0];
    c->grant_penetration(s, 1, true, false, 0, 1, RuleCategory::PENETRATE_ATTACK, EffectScope::ON_STAGE,
                         2331);
    auto &m = c->getPet(s).on_stage_storage;
    if (!m.count(233101)) {
        c->register_damage_effect(DamagePhase::BLOCK, s, DamageEffectCategory::AMP, [s](C *b, int) {
            auto &d = b->resolvedDamage;
            auto &v = b->getPet(s).on_stage_storage[233101];
            if (d.attackerId != s || !d.isRed || d.final <= 0 || any_int_or(v, -1) != b->roundCount) return;
            v = -1;
            if (!d.skip_routine_block && b->is_immune(1 - s, ImmunityType::DAMAGE, b->currentState)) {
                d.skip_routine_block = true;
                dispel_after_piercing(b, 1 - s);
            }
        });
    }
    m[233101] = c->roundCount;
    c->event_center_.register_watcher(
        EventType::EVENT_SKILL_ARMOR_RESOLVED, s, c->roundCount, 1, false,
        [s](C *b, const BattleEvent &e) {
            if (e.target == s && !e.blocked && e.actor == 1 - s) dispel_after_piercing(b, 1 - s);
        },
        WatcherScope::ON_STAGE, c->watcher_valid_id[s], 2331);
    return ok;
}
} // namespace
SKILL_EFFECT(2331, pierce)
