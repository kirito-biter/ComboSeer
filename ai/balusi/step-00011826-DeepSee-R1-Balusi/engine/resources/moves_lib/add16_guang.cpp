#include "late_defeat_seal_116A.h"
#include "../add16_blade.h"
namespace {
using namespace blade16;
template<int target> EffectResult toggle(BattleContext* c,const EffectArgs& a){
    auto& v=c->getPet(a.int_args[0]).soulmark_storage[form];
    v=any_int_or(v)==target?219:target;
    return EffectResult::kOk;
}
EffectResult amp(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    if(fierce(c,s)) c->ws.damage_add_pct[s]+=a.int_args[2];
    return EffectResult::kOk;
}
EffectResult seal(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    late_defeat_seal::arm(c,s,2013);
    return EffectResult::kOk;
}
void control(BattleContext* c,int s,int chance,int n){
    // battle_effects 控制类 13 种，排除内部的寄生对手镜像码。
    std::vector<int> pool;
    for(int id=0;id<kOfficialAbnormalStatusSlotCount;++id)
        if(id!=int(AbnormalStatusId::ParasitizeOpponent)&&abnormal_status_kind(id)==AbnormalStatusKind::Control)pool.push_back(id);
    g_core->attach_random_anomalies(c,1-s,pool,n,chance,s,ChanceSource::Skill);
}
EffectResult sky(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],rounds=a.int_args[2],chance=a.int_args[3],n=a.int_args[4];
    if(!c->is_second_mover(s))control(c,s,chance,n);
    limited_skill::during(c,s,2016,EventType::EVENT_SKILL_USED,rounds,
        [=](BattleContext* b,const BattleEvent& e){if(e.actor==s)control(b,s,chance,n);});
    return EffectResult::kOk;
}
}
SKILL_EFFECT(2011,amp)
SKILL_EFFECT(2013,seal)
static EffectResult add16_2014(BattleContext* c,const EffectArgs& a){return toggle<220>(c,a);}
SKILL_EFFECT(2014,add16_2014)
static EffectResult add16_2015(BattleContext* c,const EffectArgs& a){return toggle<221>(c,a);}
SKILL_EFFECT(2015,add16_2015)
SKILL_EFFECT(2016,sky)
