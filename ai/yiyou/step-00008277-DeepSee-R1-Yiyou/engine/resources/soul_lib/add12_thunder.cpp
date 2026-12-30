// effect_icon 1781、effect_des 475。千灭雷翼在回合开始时确定五个条件。
#include "add12_common.h"
#include "../absorb.h"
STATE_DISPLAY(2174010,"雷翼条件0","int")
STATE_DISPLAY(2174011,"雷翼条件1","int")
STATE_DISPLAY(2174020,"雷翼先制轮0","int")
STATE_DISPLAY(2174021,"雷翼先制轮1","int")
namespace {
using namespace add12;
EffectResult wings(BattleContext* c,const SoulNodeArgs& a){
    if(a.host_slot!=c->on_stage[a.owner] || !onstage_has_soul_mark(c,a.owner,2174))return EffectResult::kOk;
    int s=a.owner,o=1-s,dead=0;
    for(auto& pet:c->seerRobot[s].elfPets)if(pet.id>0 && pet.hp<=0)++dead;
    bool up=false,down=false,abnormal=false;
    for(int i=0;i<6;++i){
        up|=c->ability_levels[s][i]>0;
        down|=c->ability_levels[o][i]<0;
    }
    for(int i=0;i<=43;++i)abnormal|=g_core->has_active_anomaly(c,o,i);
    auto& p=c->getPet(s);
    if(dead>=1||p.hp==resolve_pet_max_hp(p))c->ws.must_crit[s]=true;
    c->plugin_storage[2174010+s]=(dead>=2||p.hp<c->getPet(o).hp?1:0)|
        (dead>=3||up?2:0)|(dead>=4||abnormal?4:0)|(dead>=5||down?8:0);
    return EffectResult::kOk;
}
EffectResult speed(BattleContext* c,const SoulNodeArgs& a){
    if(a.host_slot!=c->on_stage[a.owner] || !onstage_has_soul_mark(c,a.owner,2174))return EffectResult::kOk;
    if(read(c,2174020+a.owner)==c->roundCount)c->ws.preemptive_level[a.owner]+=row(c,a.owner).at(1);
    return EffectResult::kOk;
}
EffectResult lightning(BattleContext* c,const SoulNodeArgs& a){
    if(a.host_slot!=c->on_stage[a.owner] || !onstage_has_soul_mark(c,a.owner,2174))return EffectResult::kOk;
    int s=a.owner,o=1-s,f=read(c,2174010+s);
    auto& r=row(c,s);
    if(c->is_second_mover(s))c->plugin_storage[2174020+s]=c->roundCount+1;
    else{
        int n=c->ws.getTempAbilityValue(s,NumericalPropertyIndex::SPEED)*r.at(0)/100;
        absorb_hp::take(c,s,o,n,DamageKind::FIXED);
    }
    if(f&1)c->getPet(s).shield_bank_.add(ShieldBank::kSoulShieldPriority,r.at(2),2174,0);
    for(int i=0;i<6;++i){
        if(f&2)g_core->stat_change(c,s,i,r.at(3));
        if(f&4)g_core->stat_drop(c,o,i,r.at(4),s);
    }
    return EffectResult::kOk;
}
EffectResult fear(BattleContext* c,const SoulNodeArgs& a){
    if(a.host_slot!=c->on_stage[a.owner] || !onstage_has_soul_mark(c,a.owner,2174))return EffectResult::kOk;
    if(read(c,2174010+a.owner)&8)
        g_core->apply_anomaly_checked(c,a.opp,6,random_anomaly_duration(),a.owner,row(c,a.owner).at(5),ChanceSource::SoulMark);
    return EffectResult::kOk;
}
}
SOUL_PROGRAM(2174,{ADD12_NODE(BATTLE_ROUND_START,wings),ADD12_NODE(BATTLE_FIRST_MOVE_RIGHT,speed),ADD12_USE(lightning),ADD12_AFTER(fear)})
