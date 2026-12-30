#pragma once
// effect_des 209、210。持有与护盾剩余点数独立，随本次在场清除。
namespace yue16 {
constexpr int shield=209, hood=210;
inline bool has(BattleContext* c,int s,int kind) {
    return c->getPet(s).on_stage_storage.contains(2107000+kind);
}
inline void open(BattleContext* c,int s,int kind) {
    auto& p=c->getPet(s);
    if(has(c,s,kind)) return;
    p.on_stage_storage[2107000+kind]=true;
    auto& bank=kind==shield?p.shield_bank_:p.hood_bank_;
    bank.add(ShieldBank::kSoulShieldPriority,300,kind,0);
    c->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),1ULL<<(kind==shield?31:0),
                      0,0,true,EffectScope::ON_STAGE,0,2107000+kind);
    if(kind==shield) c->ws.damage_add_pct[s]+=50;
    else c->register_pink_damage_effect(PinkDamagePhase::AMP,s,[](BattleContext* b,int side){
        auto& d=b->resolvedPink;
        if(d.actor==side && d.target!=side) d.final=d.final*125/100;
    });
}
}
