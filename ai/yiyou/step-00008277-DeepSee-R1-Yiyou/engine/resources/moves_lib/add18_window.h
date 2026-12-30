#pragma once
// 人律再书 1884/1890。只在本人本次站场且回合未被消除时监听，刷新覆盖旧窗。
namespace add18_window {
template<class Callback>
void watch(BattleContext* c, int s, int effect, int rounds, bool attribute, Callback fn) {
    auto& storage = c->getPet(s).on_stage_storage;
    const int key = 44500000 + effect;
    const int serial = any_int_or(storage[key]) + 1;
    storage[key] = serial;
    const int epoch = c->round_effect_valid_id[s];
    const int start = c->round_effect_start_round(s, rounds);
    c->event_center_.register_watcher(
        EventType::EVENT_SKILL_USED, s, start, rounds, false,
        [=](BattleContext* b, const BattleEvent& e) {
            if (e.actor != 1-s || e.used_attribute != attribute || b->roundCount < start ||
                b->roundCount >= start + rounds || b->round_effect_valid_id[s] != epoch ||
                any_int_or(b->getPet(s).on_stage_storage[key]) != serial) return;
            fn(b);
        }, WatcherScope::ON_STAGE, c->watcher_valid_id[s], effect);
}
}
