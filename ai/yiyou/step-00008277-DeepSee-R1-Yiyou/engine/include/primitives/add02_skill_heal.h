#pragma once
#include <fsm/battleContext.h>

// “通过自身技能恢复”只拦技能桶的自疗，不能误封魂印、套装、药剂。
namespace skill_heal {
constexpr int key = 14490001;
constexpr int convert = 0, deny = 1;
struct Block {
    int round, epoch, target_epoch, denom;
};

// 玄武、乌拉诺斯、光之惩戒、魂帝、灭战神决和佩特菲德篇。
// 共用效果按编号走同一条路。未写绑定方的同族仍用原途径。
constexpr int denominator_key = 1449;
// 1370、1675 为句式推定，同 679/797/905/2291 的封技能回血。
constexpr int bound_ids[] = {797, 679, 905, 1199, 2291, 1449, 1370, 1675};
inline bool bound(int id) {
    for (int n : bound_ids) if (id == n) return true;
    return false;
}

// 1449 优先转伤。载体票和分母都保存在受术方，断回合移除载体，切换时一并清空。
// 返回值为空表示没有这组限制，零表示只封技能回复。
inline std::optional<int> restriction(const BattleContext* c, int target) {
    if (!c->rule_center_.has_round_type(target)) return std::nullopt;
    const auto active = [&](int id) { return c->rule_center_.has_carrier(target, id, c->roundCount); };
    if (active(1449)) {
        const auto& data = c->seerRobot[target].elfPets[c->on_stage[target]].on_stage_storage;
        return std::any_cast<int>(data.at(denominator_key));
    }
    for (int id : bound_ids) if (id != 1449 && active(id)) return 0;
    return std::nullopt;
}

// heal_impl 固定从施放方当前槽读 Block。仅在技能自疗实际查询时临时提供该视图，
// 退出技能桶时还原，既不覆盖旧族的封疗，也不要求施放者一直留场。
struct Scope {
    inline static thread_local Scope *current = nullptr;
    Scope *previous = current;
    BattleContext *ctx;
    int owner;
    Scope(BattleContext *battle, int side) : ctx(battle), owner(side) { current = this; }
    ~Scope() { restore(); current = previous; }
    static bool self(BattleContext *battle, int side) {
        if (!current || current->ctx != battle || current->owner != side) return false;
        current->restore();
        if (auto amount = restriction(battle, side)) current->expose(*amount);
        return true;
    }
private:
    using Slots = std::map<int, std::any>;
    Slots* slots = nullptr;
    Slots::node_type prior;
    int channel = 0;
    void expose(int denominator) {
        const int source = 1 - owner;
        channel = key + (denominator > 0 ? convert : deny);
        slots = &ctx->getPet(source).on_stage_storage;
        prior = slots->extract(channel);
        slots->emplace(channel, Block{ctx->roundCount, ctx->round_effect_valid_id[source],
                                     ctx->watcher_valid_id[owner], denominator});
    }
    void restore() {
        if (!slots) return;
        slots->erase(channel);
        if (prior) slots->insert(std::move(prior));
        slots = nullptr;
    }
};
} // namespace skill_heal
