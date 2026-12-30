#pragma once
#include <fsm/battleContext.h>
#include <algorithm>

namespace duel_defeat {
// effect_des 525。倒下后本人已经不计入存活数，判断最后一只必须排除本人再找队友。
inline bool lost_duel(BattleContext* c, int side, int slot) {
    if (!c || side < 0 || side > 1 || slot < 0 || slot >= 6) return false;
    auto& team = c->seerRobot[side].elfPets;
    for (const auto& mark : team[slot].marks)
        if (mark.id == 525 && mark.name == "骑士决斗·落败" && mark.count > 0)
            return std::any_of(team.begin(), team.end(), [&](const auto& p) {
                return &p != &team[slot] && p.hp > 0;
            });
    return false;
}

inline bool suppress_lost_duel_reward(BattleContext* c, int side, int source) {
    if (!lost_duel(c, side, c->on_stage[side])) return false;
    // 旧版行动后桥未订阅死亡事件。仅识别本次技能的独立击败条款，
    // 不能跳过整次行动，或吞掉“未击败”等其他条款。
    const int slot = c->executing_skill_slot(side);
    if (slot < 0 || slot >= 5) return false;
    for (const auto& rec : c->getPet(side).skills[slot].rawEffectRecords) {
        if (rec.effect_id != source) continue;
        const auto& t = rec.info;
        return t.starts_with("当回合击败对手") || t.starts_with("击败对手") ||
               t.starts_with("若当次攻击击败对手") || t.starts_with("若击败对手");
    }
    return false;
}
}  // namespace duel_defeat
