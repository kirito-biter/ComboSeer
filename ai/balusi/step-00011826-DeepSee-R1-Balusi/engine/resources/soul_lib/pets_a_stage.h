#pragma once
#include "common.h"

namespace pets_a {
// 切换后同回合若被断回合，常驻条目的 epoch 可能被刷新。所有站场节点
// 仍须核对注册时的宿主槽，不能用后来登场者的行参执行前一只的程序。
template<SoulNodeFn Fn>
EffectResult on_stage(BattleContext* ctx,const SoulNodeArgs& a) {
    if(!ctx || a.owner<0 || a.owner>1 || a.host_slot<0 || a.host_slot>=6 ||
       ctx->on_stage[a.owner]!=a.host_slot) return EffectResult::kOk;
    return Fn(ctx,a);
}
}
