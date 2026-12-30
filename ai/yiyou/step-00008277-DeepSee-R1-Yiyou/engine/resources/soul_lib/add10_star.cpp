// effect_icon 2234，effect_des 264–266。星执和解放形态均跟队伍。
#include "common.h"
namespace {
constexpr int record=223401, energy=223402, entry=223403;
void convert(BattleContext* c,int s,int slot){
    auto& mem=c->seerRobot[s].elfPets[slot].soulmark_storage;
    int left=any_int_or(mem[energy],-1);
    int highest=any_int_or(mem[record],-1);
    auto& map=c->anomaly_conversion[s];
    for(int i=0;i<=kOfficialAbnormalStatusMaxId;++i){
        if(i==33)continue;
        if(left>0 || (left<0 && i==highest))map[i]=33;
        else if(auto it=map.find(i);it!=map.end() && it->second==33)map.erase(it);
    }
}
EffectResult start(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],slot=a.int_args[2];
    if(c->is_boss_challenge || slot<0 || slot>=6)return EffectResult::kOk;
    auto& p=c->seerRobot[s].elfPets[slot];
    auto& m=p.soulmark_storage;
    // 小窗可能在首登前已经按 #94 写过抗性。只用登场上限判断监听是否已安装。
    if(m.count(entry))return EffectResult::kOk;
    int best=0,id=-1;
    for(int i=0;i<3;++i)
        for(auto [k,n]:{p.resistance.getControlSlot(i),p.resistance.getUncontrolSlot(i)}){
            if(n>best){best=n;id=k;}
            else if(n==best)id=-1;
        }
    m.try_emplace(record,id);
    m[entry]=p.numericalBase[NumericalPropertyIndex::HP];
    m.try_emplace(energy,-1);
    convert(c,s,slot);
    for(auto type:{EventType::EVENT_DEATH,EventType::EVENT_ENTER_STAGE,EventType::EVENT_ANOMALY_CONVERTED})
        c->event_center_.register_watcher(type,s,c->roundCount,0,false,
          [s,slot](BattleContext* b,const BattleEvent& ev){
            auto& host=b->seerRobot[s].elfPets[slot];
            auto& mem=host.soulmark_storage;
            int left=any_int_or(mem[energy],-1);
            if(ev.type==EventType::EVENT_ENTER_STAGE && ev.actor==s){
                if(b->on_stage[s]==slot)mem[entry]=host.numericalBase[NumericalPropertyIndex::HP];
                convert(b,s,slot);
            }
            if(ev.type==EventType::EVENT_ANOMALY_CONVERTED && ev.target==s && ev.converted_to==33)
                g_core->set_anomaly_rounds(b,s,33,3);
            if(ev.type!=EventType::EVENT_DEATH || ev.target!=s)return;
            if(ev.slot==slot && left<0){
                mem[energy]=any_int_or(mem[entry]);
                g_core->vanish_spirit(b,s,slot,s);
                convert(b,s,slot);
            }else if(left>0)mem[energy]=left+300;
          },WatcherScope::TEAM,0,2234);
    return EffectResult::kOk;
}
EffectResult spend(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],slot=a.int_args[2];
    if(c->is_boss_challenge || slot<0 || slot>=6)return EffectResult::kOk;
    auto& mem=c->seerRobot[s].elfPets[slot].soulmark_storage;
    int left=any_int_or(mem[energy],-1);
    bool heal=c->currentState==State::BATTLE_OLD_ROUND_END_2;
    // 蓓丽安特篇 S5：用技即触发。撞盔或未命中也消耗，空过、被控不消耗。
    const bool used=c->skill_use_seq[s]>c->ws.skill_use_seq_round_start[s];
    if(left<=0 || c->getPet(s).hp<=0 || (!heal && !used))return EffectResult::kOk;
    int cost=std::min(left,std::max(150,left*15/100));
    mem[energy]=left-cost;
    if(heal)g_core->heal_amount(c,s,cost);
    else g_core->deal_true_damage(c,1-s,cost,s);
    if(left==cost)convert(c,s,slot);
    return EffectResult::kOk;
}
}
SOUL_PROGRAM(2234,{
    SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,start,false,true,SoulScope::ROSTER),
    SoulMarkNodeRef(State::BATTLE_FIRST_AFTER_ACTION,spend,false,false,SoulScope::ROSTER),
    SoulMarkNodeRef(State::BATTLE_SECOND_AFTER_ACTION,spend,false,false,SoulScope::ROSTER),
    SoulMarkNodeRef(State::BATTLE_OLD_ROUND_END_2,spend,false,false,SoulScope::ROSTER)})
