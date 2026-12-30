#pragma once
#include "common.h"

// 两代雷伊共用词条 444、445。点亮方式和回合开始自解麻痹仍由各自魂印处理。
namespace leichen {
EffectResult arm(BattleContext*, const SoulNodeArgs&);
EffectResult priority(BattleContext*, const SoulNodeArgs&);
EffectResult settle(BattleContext*, const SoulNodeArgs&);
}
