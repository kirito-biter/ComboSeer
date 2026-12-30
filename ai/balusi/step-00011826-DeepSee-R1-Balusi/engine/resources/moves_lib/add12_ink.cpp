#include "use_window.h"
// effect_info 940/1493/2312，接棒按 2213 的登场事件，非限制池同 2074。
#include "common.h"
#include "limited_skill.h"
namespace {
EffectResult wind(BattleContext* c,const EffectArgs& a){
    auto v=a.int_args;
    bool sealed=c->rule_center_.has_seal_kind(1-v[0],SealKind::SEAL_ATTRIBUTE,c->roundCount);
    for(int i=0;i<6;++i)g_core->stat_change(c,v[0],i,v[2]+(sealed&&i==0?v[3]:0));
    return EffectResult::kOk;
}
EffectResult relay(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    if(c->getPet(s).hp<=0)return EffectResult::kOk;
    limited_skill::watch(c,s,1493,EventType::EVENT_ENTER_STAGE,WatcherScope::TEAM,0,
        [s](BattleContext* b,const BattleEvent& ev){
            if(ev.actor!=s)return false;
            // effect_info 1493「若自身下只登场精灵为月照星魂则转变为5回合」。
            // 死亡补位在旧轮结束前，窗口从下一次选择开始。
            int start=b->roundCount+(ev.switch_cause==static_cast<int>(SwitchCause::DEATH));
            b->rule_center_.grant_immune(s,static_cast<int>(ImmunityType::ANOMALY),coverage_all(),
                0,b->getPet(s).id==3866?5:3,start,1493,false,EffectScope::ON_STAGE,b->on_stage[s],0,1493);
            return true;
        });
    if(c->getPet(1-s).hp<=0)c->getPet(s).hp=1;
    else{
        c->getPet(s).hp=0;
        g_core->defeat_pet(c,s,c->on_stage[s],1-s,DefeatCause::HP_CONSUME);
    }
    return EffectResult::kOk;
}
EffectResult midnight(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    for(auto st:{State::BATTLE_FIRST_AFTER_ACTION,State::BATTLE_SECOND_AFTER_ACTION})
        register_round_effect(c,st,s,1493,1,{s},relay);
    return EffectResult::kOk;
}
EffectResult moon_tick(BattleContext* c,const EffectArgs& a){
    auto v=a.int_args;
    int s=v[0],o=1-s;
    if(c->roundCount<v[3]||!executed_skill_this_round(c,s)||c->getPet(o).hp<=0)return EffectResult::kOk;
    int before=c->getPet(o).hp;
    g_core->deal_pink_damage(c,o,v[1],DamageKind::PERCENT_VALUE,s);
    if(c->getPet(o).hp==before){
        auto pool=anomaly_pool_all();
        std::erase_if(pool,[](int i){return is_restriction_abnormal_status(static_cast<AbnormalStatusId>(i));});
        g_core->attach_random_anomalies(c,o,pool,v[2],100,s,ChanceSource::Skill);
    }
    return EffectResult::kOk;
}
EffectResult moon(BattleContext* c,const EffectArgs& a){
    auto v=a.int_args;
    int gain=heal_max_hp_fraction(c,v[0],v[2]);
    if(gain>0)for(auto st:{State::BATTLE_FIRST_AFTER_ACTION,State::BATTLE_SECOND_AFTER_ACTION})
        register_window_from_now(c,st,v[0],2312,v[3],{v[0],gain*v[4]/100,v[5],c->roundCount},moon_tick);
    return EffectResult::kOk;
}
}
SKILL_EFFECT(940,wind)
SKILL_EFFECT(1493,midnight)
SKILL_EFFECT(2312,moon)
