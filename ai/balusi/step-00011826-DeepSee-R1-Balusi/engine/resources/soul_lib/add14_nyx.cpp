// 1913 / 2126。登场当回合与血量变化按回合初快照判定。docs/add-14.md
#include "add14_common.h"
namespace {
using namespace add14;
enum { Night = 4329001, Entry, Guard, Block, Health, Crit, Fast, FirstEnd };
STATE_DISPLAY(4329001, "谧夜之幕截止", "int")
STATE_DISPLAY(4329002, "倪克斯登场首轮", "int")
STATE_DISPLAY(4329003, "首轮减伤", "int")
STATE_DISPLAY(4329004, "次轮封属", "int")
STATE_DISPLAY(4329005, "倪克斯回合初体力", "int")
STATE_DISPLAY(4329006, "倪克斯暴击回合", "int")
STATE_DISPLAY(4329007, "倪克斯先制回合", "int")
STATE_DISPLAY(4329008, "登场首次战阶", "int")
template <bool up> R enter(C *c, A a) {
    int s = a.int_args[0];
    put(c, s, Entry, 1);
    put(c, s, FirstEnd, 1);
    if (up)
        c->register_pink_damage_effect(PinkDamagePhase::REDUCE_EXTRA, s, [](C *b, int side) {
            if (read(b, side, Guard) && b->resolvedPink.target == side)
                b->resolvedPink.final /= 2;
        });
    return ok;
}
template <bool up> R start(C *c, A a) {
    int s = a.int_args[0];
    put(c, s, Health, c->getPet(s).hp);
    if (read(c, s, Block) == c->roundCount + 1)
        seal(c, s, up ? 2126 : 1913, true, false, 1);
    bool guard = read(c, s, Entry) && boosted(c, 1 - s);
    put(c, s, Entry, 0);
    put(c, s, Guard, guard);
    if (guard) {
        for (auto &x : c->ws.damage_reduce_add[s])
            if (!x) {
                x = 50;
                break;
            }
        put(c, s, Block, c->roundCount + 2);
    }
    return ok;
}
template <bool up> R priority(C *c, A a) {
    int s = a.int_args[0];
    if (read(c, s, Night) > c->roundCount) {
        if (attack(c, 1 - s))
            c->ws.priority_nullified[1 - s] = true;
        if (attack(c, s))
            c->ws.must_hit_grant[s] = true;
    }
    if (read(c, s, Fast) == c->roundCount + 1 && (up || attack(c, s)))
        ++c->ws.preemptive_level[s];
    if (read(c, s, Crit) == c->roundCount + 1 && attack(c, s))
        c->ws.must_crit[s] = true;
    return ok;
}
R before(C *c, A a) {
    int s = a.int_args[0];
    if (read(c, s, Crit) == c->roundCount + 1 && attack(c, s))
        all(c, 1 - s, -1);
    return ok;
}
R after(C *c, A a) {
    int s = a.int_args[0];
    if (read(c, s, Crit) == c->roundCount + 1 && c->skill_use_seq[s] > c->ws.skill_use_seq_round_start[s] &&
        c->ws.skill_type_view[s] == int(SkillType::Attribute))
        g_core->apply_anomaly(c, 1 - s, 30, random_anomaly_duration(), s);
    return ok;
}
template <bool up> R end(C *c, A a) {
    int s = a.int_args[0];
    auto &p = c->getPet(s);
    if (read(c, s, FirstEnd)) {
        put(c, s, FirstEnd, 0);
        int gap = 0;
        for (int i = 0; i < 6; ++i)
            gap += std::abs(c->ability_levels[s][i] - c->ability_levels[1 - s][i]);
        if (gap >= (up ? 12 : 3)) {
            if (up)
                g_core->dispel_active_anomalies(c, s);
            put(c, s, Night, c->roundCount + 3);
        }
    }
    if (read(c, s, Night) > c->roundCount + (up ? 0 : 1)) {
        int points = 1;
        if (up)
            for (auto &m : p.skills)
                points = std::max(points, m.maxPP);
        g_core->pp_restore(c, s, points, false);
    }
    int hp = read(c, s, Health);
    if (p.hp > hp)
        put(c, s, Crit, c->roundCount + 2);
    else {
        if (up || p.hp == hp)
            put(c, s, Fast, c->roundCount + 2);
        if (up || p.hp < hp) {
            int n = resolve_pet_max_hp(p) / 3;
            restore_hp14(c, s, n);
            if (up)
                pink(c, s, n);
        }
    }
    return ok;
}
#define NYX(v)                                                                                               \
    ADD14_NODE(OPERATION_ENTER_EXIT_STAGE, enter<v>), ADD14_NODE(BATTLE_ROUND_START, start<v>),              \
        ADD14_NODE(BATTLE_FIRST_MOVE_RIGHT, priority<v>), ADD14_NODE(BATTLE_ROUND_END, end<v>)
SOUL_PROGRAM(1913, {NYX(false)});
SOUL_PROGRAM(2126,
             {NYX(true), ADD14_NODE(BATTLE_FIRST_BEFORE_SKILL_HIT, before),
              ADD14_NODE(BATTLE_SECOND_BEFORE_SKILL_HIT, before),
              ADD14_NODE(BATTLE_FIRST_AFTER_ACTION, after), ADD14_NODE(BATTLE_SECOND_AFTER_ACTION, after)});
} // namespace
