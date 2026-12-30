// 1918 / 2245。次元之镜只听主动切换，逆维矩阵听每次登场。docs/add-14.md
#include "add14_common.h"
namespace {
using namespace add14;
enum { Until = 4333001, Count, Guard, Restore, Weak, Expire, Empty, Seq };
STATE_DISPLAY(4333001, "命中失效截止", "int")
STATE_DISPLAY(4333002, "次元必暴剩余", "int")
STATE_DISPLAY(4333003, "矩阵减伤", "int")
STATE_DISPLAY(4333004, "矩阵恢复", "int")
STATE_DISPLAY(4333005, "镜减伤技能", "int")
STATE_DISPLAY(4333006, "镜减伤截止", "int")
STATE_DISPLAY(4333007, "登场空槽", "int")
STATE_DISPLAY(4333008, "次元结算序号", "int")
bool low(const Skills &m) { return m.id > 0 && m.pp >= 0 && m.pp <= (m.maxPP + 2) / 3; }
template <bool up> void trigger(C *c, int s) {
    int i = zero(c, s, up ? 2245 : 1918);
    put(c, s, Count, 2);
    if (!up && i >= 0) {
        auto &m = c->getPet(1 - s).skills[i];
        if (m.type == SkillType::Attribute)
            restore_hp14(c, s, resolve_pet_max_hp(c->getPet(s)) / 3);
        else {
            put(c, s, Weak, m.id);
            put(c, s, Expire, c->roundCount + 2);
        }
    }
}
template <bool up> R enter(C *c, A a) {
    int s = a.int_args[0];
    put(c, s, Until, c->roundCount + 2);
    int mask = 0;
    for (int i = 0; i < 5; ++i)
        if (c->getPet(1 - s).skills[i].id > 0 && !c->getPet(1 - s).skills[i].pp)
            mask |= 1 << i;
    put(c, s, Empty, mask);
    if (up && c->currentState == State::OPERATION_ENTER_EXIT_STAGE)
        trigger<true>(c, s);
    watch(c, s, up ? EventType::EVENT_ENTER_STAGE : EventType::EVENT_SWAP, [s](C *b, const BattleEvent &e) {
        if (e.actor != s) {
            put(b, s, Weak, 0);
            trigger<up>(b, s);
        }
    });
    if (up)
        c->register_pink_damage_effect(PinkDamagePhase::REDUCE_EXTRA, s, [](C *b, int side) {
            auto &d = b->resolvedPink;
            if (d.target == side && d.tier == PinkDamageTier::FIXED && read(b, side, Guard))
                d.final /= 2;
        });
    return ok;
}
template <bool up> R start(C *c, A a) {
    int s = a.int_args[0], t = 1 - s;
    bool guard = false, restore = false;
    if (up)
        for (auto &m : c->getPet(t).skills)
            if (low(m)) {
                if (m.type == SkillType::Attribute)
                    restore = true;
                else
                    guard = true;
            }
    put(c, s, Guard, guard);
    put(c, s, Restore, restore);
    int i = c->roundChoice[t][1];
    if (c->roundChoice[t][0] == 1 && i >= 0 && i < 5) {
        auto &m = c->getPet(t).skills[i];
        if (!up && read(c, s, Expire) > c->roundCount && read(c, s, Weak) == m.id)
            guard = true;
        if (read(c, s, Until) > c->roundCount && (up ? low(m) : bool(read(c, s, Empty) & (1 << i))))
            c->rule_center_.grant_hit_invalid(s, -1, up ? 2245 : 1918, int(HitInvalidMode::kEffectsOnly), 0,
                                              m.type == SkillType::Attribute, EffectScope::ON_STAGE, 0, 1,
                                              c->roundCount);
    }
    if (guard)
        for (auto &v : c->ws.damage_reduce_add[s])
            if (!v) {
                v = 50;
                break;
            }
    return ok;
}
R priority(C *c, A a) {
    int s = a.int_args[0];
    if (attack(c, s) && read(c, s, Count) > 0)
        c->ws.must_crit[s] = true;
    return ok;
}
template <bool up> R after(C *c, A a) {
    int s = a.int_args[0];
    if (c->skill_use_seq[s] <= c->ws.skill_use_seq_round_start[s] ||
        c->ws.skill_type_view[s] == int(SkillType::Attribute))
        return ok;
    if (read(c, s, Seq) == int(c->skill_use_seq[s]))
        return ok;
    put(c, s, Seq, c->skill_use_seq[s]);
    if (read(c, s, Count))
        put(c, s, Count, read(c, s, Count) - 1);
    if (c->crit_happened[s])
        zero(c, s, up ? 2245 : 1918);
    else
        g_core->drain_hp(c, s, 1 - s, 3);
    return ok;
}
R end(C *c, A a) {
    int s = a.int_args[0];
    if (read(c, s, Restore))
        restore_hp14(c, s, resolve_pet_max_hp(c->getPet(s)) / 3);
    return ok;
}
#define MIRROR(v)                                                                                            \
    ADD14_NODE(OPERATION_ENTER_EXIT_STAGE, enter<v>), ADD14_NODE(BATTLE_ROUND_START, start<v>),              \
        ADD14_NODE(BATTLE_FIRST_MOVE_RIGHT, priority), ADD14_NODE(BATTLE_FIRST_AFTER_ACTION, after<v>),      \
        ADD14_NODE(BATTLE_SECOND_AFTER_ACTION, after<v>)
SOUL_PROGRAM(1918, {MIRROR(false)});
SOUL_PROGRAM(2245, {MIRROR(true), ADD14_NODE(BATTLE_OLD_ROUND_END_2, end)});
} // namespace
