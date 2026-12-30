// effect_info 2326 击败后等到补位，2328 后手威力。见 docs/add-02.md
#include "add02_common.h"
#include "../add02_charm.h"
namespace {
using namespace add02;
R late(C *c, A a) {
    int s = a.int_args[0];
    auto &v = c->ws.skill_power_view[s];
    if (!acting_side_is_first(c)) v = int(v) * (100 + a.int_args[2]) / 100;
    return ok;
}
R charm(C *c, A a) {
    int s = a.int_args[0];
    // 固定伤害可能先于红伤致死，在本次攻击结算完成后再等死切。
    later(c, s, 2326, after(c),
          [](C *b, A args) {
              int owner = args.int_args[0];
              if (b->getPet(1 - owner).hp > 0) return ok;
              b->event_center_.register_watcher(
                  EventType::EVENT_ENTER_STAGE, owner, b->roundCount, 0, true,
                  [owner](C *x, const BattleEvent &e) {
                      if (e.actor == 1 - owner) charm02::apply(x, owner);
                  },
                  WatcherScope::ON_STAGE, b->watcher_valid_id[owner], 2326);
              return ok;
          },
          {s, 1 - s});
    return ok;
}
} // namespace
SKILL_EFFECT(2328, late)
SKILL_EFFECT(2326, charm)
