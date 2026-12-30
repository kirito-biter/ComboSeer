// effect_icon 1389、1690。失强化反应与攻击后的盾分支分别判石化实际落地。
#include "pets_a_stage.h"
#include "../moves_lib/add09_carrier.h"
#include "../absorb.h"
#include "fix51e_shield.h"
namespace {
using Node=const SoulNodeArgs&;
constexpr auto ok=EffectResult::kOk;
int boosts(BattleContext* c,int s){
    int n=0;
    for(int i=0;i<6;i++)n+=std::max(0,int(c->ability_levels[s][i]));
    return n;
}
bool stone(BattleContext* c,int s,int chance){
    auto r=g_core->apply_anomaly_checked(c,1-s,9,random_anomaly_duration(),s,chance,ChanceSource::SoulMark);
    return anomaly_triggered(r);
}
EffectResult enter(BattleContext* c,Node a){
    int s=a.owner,id=c->getPet(s).soulMark.id;
    if(id==2077)for(int i:{2,3})g_core->stat_change(c,s,i,c->getPet(s).soulMark.args.owned_int_args.at(0));
    c->event_center_.register_watcher(EventType::EVENT_STAT_BOOSTS_LOST,s,c->roundCount,0,false,
        [s,id](BattleContext* b,const BattleEvent& ev){
            if(ev.target!=s)return;
            auto& p=b->getPet(s);
            auto& db=p.soulMark.args.owned_int_args;
            int offset=id==2077?1:0;
            if(stone(b,s,db.at(offset)))return;
            g_core->break_round_effects(b,1-s);
            p.shield_bank_.add(ShieldBank::kSoulShieldPriority,resolve_pet_max_hp(p)/db.at(offset+1),id,0);
            // M26- T46，消强补的盾随本人下场消失，不动其他来源。
            soul_shield::expire_on_leave(b,s,id);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],id);
    return ok;
}
EffectResult finish(BattleContext* c,Node a){
    if(!boosts(c,a.owner))g_core->dispel_active_anomalies(c,a.owner);
    return ok;
}
EffectResult attack(BattleContext* c,Node a){
    int s=a.owner,t=1-s;
    if(c->skill_use_seq[s]==c->ws.skill_use_seq_round_start[s]||
       c->ws.skill_type_view[s]==int(SkillType::Attribute))return ok;
    auto& p=c->getPet(s);
    auto& db=p.soulMark.args.owned_int_args;
    bool up=p.soulMark.id==2077;
    int shield=p.shield_bank_.total();
    if(up&&shield){
        // 绊 S3-1 先按盾值比例吸取、石化或补强，S3-2 才数强化段。
        int amount=shield*db.at(4)/100;
        absorb_hp::take(c,s,t,amount,DamageKind::PERCENT_VALUE);
        if(!stone(c,s,db.at(5)))
            for(int i=0;i<6;++i)g_core->stat_change(c,s,i,db.at(6));
    }
    int n=boosts(c,s);
    if(n)g_core->deal_pink_damage(c,t,n*db.at((up||shield)?3:2),DamageKind::FIXED,s);
    if(!up&&shield&&!stone(c,s,db.at(4)))
        for(int i=0;i<6;++i)g_core->stat_change(c,s,i,db.at(5));
    return ok;
}
#define GRIP_ENTER SOUL_NODE(State::OPERATION_ENTER_EXIT_STAGE,&pets_a::on_stage<enter>,false,false,SoulScope::STAGE,true)
#define GRIP_AT(st,fn) SOUL_NODE(State::BATTLE_##st,&pets_a::on_stage<fn>,false,false,SoulScope::STAGE,true)
SOUL_PROGRAM(1753,{GRIP_ENTER,GRIP_AT(FIRST_AFTER_ACTION,attack),GRIP_AT(SECOND_AFTER_ACTION,attack)})
SOUL_PROGRAM(2077,{GRIP_ENTER,GRIP_AT(FIRST_AFTER_ACTION,attack),GRIP_AT(SECOND_AFTER_ACTION,attack),GRIP_AT(ROUND_END,finish)})
#undef GRIP_ENTER
#undef GRIP_AT
}
