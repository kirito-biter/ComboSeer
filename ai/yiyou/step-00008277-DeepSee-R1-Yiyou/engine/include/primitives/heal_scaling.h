#pragma once
#include <algorithm>
#include <cstdint>
#include <limits>
#include <stdexcept>

// 术语一:55、十:68。星赎独立乘算，减疗归零后不会再补回。取整只在最后做一次。
// 普通恢复入账和天堂极龙兽预估溢出共用，调用方负责封回血与状态生效条件。
inline int scaled_heal_amount(int amount, int modifier, bool redemption) {
    const int64_t pct = std::max<int64_t>(0, int64_t{100} + modifier);
    const __int128 result = static_cast<__int128>(amount) * pct * (redemption ? 130 : 100) / 10000;
    if (result > std::numeric_limits<int>::max())
        throw std::runtime_error("heal_impl: 恢复量溢出");
    return result > 0 ? static_cast<int>(result) : 0;
}
