// effect_info 1634 / 1961. See docs/add-07.md and scenario 10700.
#include "add07_shields.h"
namespace {
EffectResult first(BattleContext* ctx,const EffectArgs& a) {
    const int s=a.int_args[0];
    if(ctx->getPet(s).hp<250) ctx->ws.guaranteed_first[s]=std::max(1,ctx->ws.guaranteed_first[s]);
    return EffectResult::kOk;
}
EffectResult convert(BattleContext* ctx,const EffectArgs& a) {
    EFFECT_ARG_GUARD(a.int_count>=4,1961,a,"counts, cap");
    int s=a.int_args[0];
    self_shield::expire_on_leave(ctx, s, 1961, 1961, true);
    ctx->register_pink_damage_effect(PinkDamagePhase::PINK_TO_HOOD,s,
        [s,left=a.int_args[2],room=a.int_args[3]](BattleContext* b,int) mutable {
            auto& r=b->resolvedPink;
            if(r.target!=s || r.final<=0 || left<=0 || room<=0) return;
            int gain=std::min(room,r.final);
            b->getPet(s).hood_bank_.add(0,gain,1961,0);
            room-=gain;
            --left;
            r.to_hood=true;
            r.final=0;
        });
    return EffectResult::kOk;
}
}
SKILL_EFFECT(1634,first)
SKILL_EFFECT(1961,convert)
