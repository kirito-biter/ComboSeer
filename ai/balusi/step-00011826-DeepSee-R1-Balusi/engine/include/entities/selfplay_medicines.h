#pragma once

#include <entities/seer-robot.h>

namespace selfplay {
// 巅峰库存是跑批参数，不改变服务器的默认背包。
constexpr int kSpecialCount = 5;
constexpr int kRegularCount = 50;
inline MedicineStock peak_stock(int special = kSpecialCount, int regular = kRegularCount) {
    MedicineStock stock;
    if (special > 0) {
        for (int id : {300749, 300750, 300751}) stock.emplace(id, special);
    }
    if (regular > 0) {
        for (int id : {300656, 300861, 300018}) stock.emplace(id, regular);
    }
    return stock;
}

inline bool special_item(int id) {
    return id == 300749 || id == 300750 || id == 300751;
}
}  // namespace selfplay
