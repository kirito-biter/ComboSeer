// 2522，effect_des 531/532。https://wiki.biligame.com/seer/精灵:4147
#include "common.h"
#include "../add13_drain.h"
#include "../add13_moon.h"
#include "../gaia_wudao_runtime.h"
STATE_DISPLAY(41470531,"血月持有方（1/2）","int")
STATE_DISPLAY(41470532,"寒月持有方（1/2）","int")
STATE_DISPLAY(41470001,"双月永久停止转移","bool")
STATE_DISPLAY(41470002,"双月恢复转移轮","int")
namespace {
using namespace moon13;
constexpr auto ok=EffectResult::kOk;
void moveMoon(BattleContext* c,int moon){
    const int x=c->getPet(0).hp,y=c->getPet(1).hp;
    if(get(c,stopped)||c->roundCount<get(c,next)||x==y)return;
    set(c,moon,moon==cold?(x<y?1:2):(x>y?1:2));
    if(get(c,cold)==get(c,blood))set(c,next,c->roundCount+4);
}
EffectResult begin(BattleContext* c,const SoulNodeArgs& a){
    moveMoon(c,cold);
    for(int i:{0,1}){
        if(held(c,i,blood))gaia_side_set(c,i,kGaiaShield2574Key,c->roundCount+1);
        if(held(c,i,cold))c->rule_center_.grant_chance_gate(1-i,2522,ChanceTag::AnomalyAttach,
            50,0,-1,kChanceSourceAll,1,c->roundCount,EffectScope::TEAM);
    }
    if(c->on_stage[a.owner]==a.host_slot){
        auto& me=c->getPet(a.owner);
        me.on_stage_storage[2522]=me.hp;
    }
    return ok;
}
EffectResult end(BattleContext* c,const SoulNodeArgs&){
    moveMoon(c,blood);
    return ok;
}
EffectResult priority(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner,t=a.opp;
    if(any_int_or(c->getPet(s).on_stage_storage[252201])==c->roundCount+1)
        ++c->ws.preemptive_level[s];
    int i=c->roundChoice[t][1];
    if(c->roundChoice[t][0]!=1||i<0||i>=5)return ok;
    auto& k=c->getPet(t).skills[i];
    if(k.priority>0){
        if(k.type==SkillType::Attribute){
            if(!held(c,s,cold))c->ws.preemptive_level[t]-=(k.priority+1)/2;
        }else if(!held(c,s,blood))c->ws.damage_reduce_mul[s][3]=50;
    }
    return ok;
}
EffectResult after(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner,t=a.opp;
    if(c->skill_use_seq[s]<=c->ws.skill_use_seq_round_start[s]||
       c->ws.skill_type_view[s]==static_cast<int>(SkillType::Attribute))return ok;
    if(held(c,s,blood)){
        int amt=resolve_pet_max_hp(c->getPet(t))*30/100;
        add13::drainPercent(c,s,amt);
    }
    if(held(c,s,cold))g_core->apply_anomaly(c,t,15,random_anomaly_duration(),s);
    return ok;
}
EffectResult compare(BattleContext* c,const SoulNodeArgs& a){
    auto& me=c->getPet(a.owner);
    int hp=any_int_or(me.on_stage_storage[2522]);
    if(me.hp>hp){
        g_core->dispel_active_anomalies(c,a.owner);
        for(int i=0;i<6;++i)g_core->stat_change(c,a.owner,i,1);
    }else if(me.hp<hp){
        g_core->apply_anomaly(c,a.opp,43,1+1,a.owner);
        me.on_stage_storage[252201]=c->roundCount+2;
    }else g_core->pp_restore(c,a.owner,1,false);
    return ok;
}
}
SOUL_PROGRAM(2522,{
    SOUL_NODE(State::BATTLE_ROUND_START,&begin,false,false,SoulScope::ROSTER,true),
    SOUL_NODE(State::BATTLE_ROUND_REDUCTION_NEW_ROUND_END,&end,false,false,SoulScope::ROSTER,true),
    SOUL_NODE(State::BATTLE_FIRST_MOVE_RIGHT,&priority,false,false,SoulScope::STAGE,true),
    SOUL_NODE(State::BATTLE_FIRST_AFTER_ACTION,&after,false,false,SoulScope::STAGE,true),
    SOUL_NODE(State::BATTLE_SECOND_AFTER_ACTION,&after,false,false,SoulScope::STAGE,true),
    SOUL_NODE(State::BATTLE_ROUND_END,&compare,false,false,SoulScope::STAGE,true)
})
