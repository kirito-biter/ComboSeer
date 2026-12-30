// 1633，按 529 的同一原始分数交换。优劣在对调前判定。
#include "common.h"
namespace {
EffectResult exchange(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=4,1633,a,"概率、异常");
    int s=a.int_args[0],t=1-s;
    int& x=ctx->getPet(s).hp;
    int& y=ctx->getPet(t).hp;
    int m=max_hp_of(ctx,s),n=max_hp_of(ctx,t);
    if(x<=0||y<=0||m<=0||n<=0)return EffectResult::kOk;
    long long left=1LL*x*n,right=1LL*y*m;
    x=std::clamp<int>(right/n,1,m);
    y=std::clamp<int>(left/m,1,n);
    if(left>right)g_core->apply_anomaly_checked(ctx,t,a.int_args[3],random_anomaly_duration(),s,a.int_args[2],ChanceSource::Skill);
    return EffectResult::kOk;
}
}
SKILL_EFFECT(1633,exchange);
