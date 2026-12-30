#pragma once
namespace add14 {
struct Totem {
    int until = -1, entry = -1, block = -1, slow = -1;
    bool active = false, used = false;
    int blessings = 0;
    uint64_t mask = 0;
};
inline Totem &totem(BattleContext *c, int s) {
    auto &v = c->plugin_storage[4288000 + s];
    if (!std::any_cast<Totem>(&v))
        v = Totem{};
    return *std::any_cast<Totem>(&v);
}
} // namespace add14
