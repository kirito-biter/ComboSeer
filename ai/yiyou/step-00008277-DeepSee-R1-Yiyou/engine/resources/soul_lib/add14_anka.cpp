// effect_icon 1814/2418, effect_des 131/296. 见 docs/add-14.md。
#include "add14_common.h"
#include "../moves_lib/add09_carrier.h"
namespace {
using namespace add14;
enum { Sun = 4219001, Heart, NextHeart, NextPriority, HeartHit, HeartReady };
STATE_DISPLAY(4219001, "灼阳之焰", "int")
STATE_DISPLAY(4219002, "灼心之焰剩余攻击", "int")
STATE_DISPLAY(4219003, "灼心之焰补偿回合", "int")
STATE_DISPLAY(4219004, "烧伤先制回合", "int")
STATE_DISPLAY(4219005, "灼心命中", "int")
STATE_DISPLAY(4219006, "灼心待结算", "int")
template <bool upgraded> R enter(C *c, A a) {
    int s = a.int_args[0], t = 1 - s;
    if (upgraded)
        put(c, s, Sun, 1);
    watch(c, s, EventType::EVENT_STAT_BOOSTS_LOST, [s, t](C *b, const BattleEvent &e) {
        if (e.target != s)
            return;
        auto apply = [&](int status) {
            auto r = g_core->apply_anomaly(b, t, status, random_anomaly_duration(), s);
            return anomaly_triggered(r);
        };
        bool burn = upgraded && apply(2);
        if (!apply(22) && !burn) {
            if (upgraded)
                put(b, s, Sun, 1);
            else
                put(b, s, NextHeart, b->roundCount + 2);
        }
    });
    watch(c, s, EventType::EVENT_SKILL_USED, [s, t](C *b, const BattleEvent &e) {
        if (e.used_attribute)
            return;
        if (e.actor == t && read(b, s, Sun) && !boosted(b, s) &&
            g_core->restraint_multiplier(b->getPet(t).elementalAttributes.data(),
                                         b->getPet(s).elementalAttributes.data()) > 1)
            all(b, s, 1);
        if (e.actor == s && read(b, s, HeartReady) && read(b, s, Heart))
            put(b, s, Heart, read(b, s, Heart) - 1);
    });
    watch(c, s, EventType::EVENT_HIT, [s](C *b, const BattleEvent &e) {
        if (e.actor != s || b->ws.skill_type_view[s] == int(SkillType::Attribute))
            return;
        if (read(b, s, Sun)) {
            put(b, s, Sun, 0);
            all(b, s, 1);
        }
        if (read(b, s, HeartReady))
            put(b, s, HeartHit, 1);
    });
    return ok;
}
R priority(C *c, A a) {
    int s = a.int_args[0];
    if (read(c, s, NextPriority) == c->roundCount + 1)
        ++c->ws.preemptive_level[s];
    bool heart = attack(c, s) && (read(c, s, Heart) || read(c, s, NextHeart) == c->roundCount + 1);
    put(c, s, HeartReady, heart);
    if (attack(c, s) && (heart || read(c, s, Sun))) {
        c->ws.preemptive_level[s] += int(heart) + int(read(c, s, Sun) != 0);
        c->ws.must_crit[s] = true;
    }
    return ok;
}
R after(C *c, A a) {
    int s = a.int_args[0];
    if (read(c, s, HeartHit)) {
        put(c, s, HeartHit, 0);
        put(c, s, HeartReady, 0);
        int i = choose_soul_range(*c, 1814, 1, s, s, 0, 5), j = choose_soul_range(*c, 1814, 2, s, s, 0, 4);
        g_core->stat_change(c, s, i, 1);
        g_core->stat_change(c, s, j + (j >= i), 1);
    }
    return ok;
}
template <bool upgraded> R end(C *c, A a) {
    int s = a.int_args[0], t = 1 - s;
    if (g_core->has_active_anomaly(c, t, 2)) {
        for (int i = 0; i < 6; ++i)
            g_core->stat_drop(c, t, i, upgraded ? std::max(1, 1 + int(c->ability_levels[t][i])) : 1, s);
        put(c, s, NextPriority, c->roundCount + 2);
    } else if (g_core->break_round_effects(c, t) != BreakResult::SUCCESS) {
        int cap = resolve_pet_max_hp(c->getPet(s));
        int got = restore_hp14(c, s, cap / 3);
        pink(c, s, upgraded ? got : cap / 3);
        if (upgraded && c->getPet(s).hp < cap) {
            auto &moves = c->getPet(t).skills;
            g_core->pp_reduce(c, t, 1);
            // 第五先扣，余槽只削高于第五的差额；公共原语仅提供全体扣点和单槽归零。
            if (moves[4].pp >= 0)
                for (int i = 0; i < 4; ++i)
                    if (moves[i].pp > moves[4].pp) {
                        int lost = moves[i].pp - moves[4].pp;
                        moves[i].pp = moves[4].pp;
                        c->event_center_.emit(BattleEvent{EventType::EVENT_PP_REDUCED, s, t, lost,
                                                          int(c->currentState), -1, false, i});
                    }
        }
    }
    return ok;
}
#define ANKA(v)                                                                                              \
    {ADD14_NODE(OPERATION_ENTER_EXIT_STAGE, enter<v>), ADD14_NODE(BATTLE_FIRST_MOVE_RIGHT, priority),        \
     ADD14_NODE(BATTLE_FIRST_AFTER_ACTION, after), ADD14_NODE(BATTLE_SECOND_AFTER_ACTION, after),            \
     ADD14_NODE(BATTLE_ROUND_END, end<v>)}
SOUL_PROGRAM(1814, ANKA(false));
SOUL_PROGRAM(2418, ANKA(true));
} // namespace
