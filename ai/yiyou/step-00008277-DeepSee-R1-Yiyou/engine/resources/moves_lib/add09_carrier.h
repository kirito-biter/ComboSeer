#pragma once
#include <primitives/battle_primitives.h>

// effect_des 319。“未触发”的反面是指定的异常实际生效。转化为另一异常不满足。
inline bool anomaly_triggered(ApplyAnomalyResult r) {
    return r == ApplyAnomalyResult::SUCCESS ||
           r == ApplyAnomalyResult::REPLACED_EXISTING ||
           r == ApplyAnomalyResult::DURATION_EXTENDED;
}
