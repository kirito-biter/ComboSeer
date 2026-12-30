// 2271 消强或吸强后按异常落地结果回退，11702。
#include "limited_skill.h"
#include "../add17_common.h"
static void armCrit(BattleContext *b, int s, int n) {
    b->getPet(s).on_stage_storage[227100] = n;
    limited_skill::watch(b, s, 2271, EventType::EVENT_BEFORE_SKILL_HIT, WatcherScope::ON_STAGE, 0,
                         [s](BattleContext *x, const BattleEvent &ev) {
                             if (ev.actor != s || !selected_skill_is_attack(x, s))
                                 return false;
                             x->ws.must_crit[s] = true;
                             auto &count = x->getPet(s).on_stage_storage[227100];
                             int left = any_int_or(count) - 1;
                             count = left;
                             return left <= 0;
                         });
}
static EffectResult boostLost(BattleContext *c, const EffectArgs &a) {
    auto v = a.int_args;
    int s = v[0], pct = v[3], id = v[4], n = v[5];
    // 28886 会先消强再断回合。两个事件在同一次投递中按顺序处理，
    // 不能拿投递时已更新的回合版本否决先发生的消强。
    const int start = c->round_effect_start_round(s, v[2]);
    c->getPet(s).on_stage_storage[227101] = 0;
    register_round_effect(c, State::BATTLE_ROUND_REDUCTION_NEW_ROUND_END, s, 2271, v[2],
                          {s, n, start + v[2] - 1}, [](BattleContext *b, const EffectArgs &a) {
                              int owner = a.int_args[0];
                              if (b->roundCount == a.int_args[2] &&
                                  !any_int_or(b->getPet(owner).on_stage_storage[227101]))
                                  armCrit(b, owner, a.int_args[1]);
                              return a17::ok;
                          });
    limited_skill::watch(c, s, 2271, EventType::EVENT_BREAK, WatcherScope::ON_STAGE,
                         start + v[2] - c->roundCount, [s](BattleContext *b, const BattleEvent &e) {
                             if (e.target != s)
                                 return false;
                             limited_skill::cancel(b, s, 2271, EventType::EVENT_STAT_BOOSTS_LOST);
                             return true;
                         });
    limited_skill::during(
        c, s, 2271, EventType::EVENT_STAT_BOOSTS_LOST, v[2],
        [=](BattleContext *b, const BattleEvent &e) {
            if (e.target != s)
                return;
            b->getPet(s).on_stage_storage[227101] = 1;
            if (a17::status(b, s, id, ChanceSource::Skill, pct))
                return;
            armCrit(b, s, n);
        },
        false);
    return a17::ok;
}
SKILL_EFFECT(2271, boostLost)
