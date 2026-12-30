// effect_icon 1861。换人事件仅标记当轮，两轮仍分别在回合初与战阶末转动。docs/add-14.md
#include "add14_common.h"
namespace {
using namespace add14;
constexpr int swapTurn = 4275001, fast = 4275002, vulnerable = 4275003;
STATE_DISPLAY(4275001, "命运双轮", "int")
STATE_DISPLAY(4275002, "界先制回合", "int")
STATE_DISPLAY(4275003, "界增伤回合", "int")
R enter(C *c, A a) {
    int s = a.int_args[0];
    watch(c, s, EventType::EVENT_SWAP, [s](C *b, const BattleEvent &e) {
        if (e.actor != s)
            put(b, s, swapTurn, b->roundCount + 1);
    });
    c->register_pink_damage_effect(PinkDamagePhase::AMP, s, [](C *b, int side) {
        auto &d = b->resolvedPink;
        if (d.target != side && read(b, side, vulnerable) == b->roundCount + 1)
            d.final = d.final * 130 / 100;
    });
    return ok;
}
R start(C *c, A a) {
    int s = a.int_args[0];
    bool both = read(c, s, swapTurn) == c->roundCount + 1;
    bool up = both || roll_soul_percent(*c, 1861, 2, s, s, 50);
    if (up) {
        all(c, s, 1);
        auto &p = c->getPet(s);
        auto grant = [](auto &bank) {
            if (bank.quantity_of(1861))
                bank.refresh_source(1861, 200);
            else
                bank.add(ShieldBank::kSoulShieldPriority, 200, 1861, 0);
        };
        grant(p.shield_bank_);
        grant(p.hood_bank_);
    }
    if (!up || both) {
        zero(c, s, 1861);
        c->grant_immunity(1 - s, ImmunityType::SKILL_HEAL_BLOCK, coverage_all(), 0, 1, 0, false,
                          EffectScope::ON_STAGE, 0, 1861);
    }
    return ok;
}
R end(C *c, A a) {
    int s = a.int_args[0];
    bool both = read(c, s, swapTurn) == c->roundCount + 1;
    bool drop = both || roll_soul_percent(*c, 1861, 3, s, 1 - s, 50);
    if (drop) {
        all(c, 1 - s, -1);
        put(c, s, vulnerable, c->roundCount + 2);
    }
    if (!drop || both) {
        restore_hp14(c, s, resolve_pet_max_hp(c->getPet(s)) / 3);
        put(c, s, fast, c->roundCount + 2);
    }
    return ok;
}
R priority(C *c, A a) {
    int s = a.int_args[0];
    if (read(c, s, fast) == c->roundCount + 1)
        ++c->ws.preemptive_level[s];
    return ok;
}
SOUL_PROGRAM(1861, {ADD14_NODE(OPERATION_ENTER_EXIT_STAGE, enter), ADD14_NODE(BATTLE_ROUND_START, start),
                    ADD14_NODE(BATTLE_FIRST_MOVE_RIGHT, priority), ADD14_NODE(BATTLE_ROUND_END, end)});
} // namespace
