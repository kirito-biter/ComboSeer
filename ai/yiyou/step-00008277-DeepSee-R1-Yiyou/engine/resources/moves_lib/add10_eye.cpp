// effect_info 2559 / effect_des 564，混沌战斗 93 = 222 + 11。
#include "common.h"
namespace {
EffectResult chaos(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],i=c->roundChoice[s][1];
    if(c->roundChoice[s][0]==1 && i>=0 && i<5){
        const auto& e=c->getPet(s).skills[i].element;
        // skill_types.cn 含混沌的复合系。技能 element[0] 储存组合编号。
        constexpr int chaosTypes[]={89,92,93,94,96,98,99,105,106,107,110,111,114,131,222};
        for(int id:chaosTypes)if(e[0]==id || e[1]==id)c->ws.force_involve[s]=true;
    }
    return EffectResult::kOk;
}
void eye(BattleContext* c,int s,int i,int id){
    for(auto& p:c->seerRobot[s].elfPets)if(p.id==3797 && p.skills[i].id==29446){
        p.elementalAttributes={11,0};
        p.soulmark_storage[255900]=1;
    }
    c->plugin_storage[2559000+s]=true;
    for(auto event:{EventType::EVENT_ENTER_STAGE,EventType::EVENT_TAKE_DAMAGE})
        c->event_center_.register_watcher(event,s,c->roundCount,0,false,
            [s](BattleContext* b,const BattleEvent& ev){
                if(ev.type==EventType::EVENT_ENTER_STAGE){
                    if(ev.actor!=s)return;
                }else if(ev.target!=s || ev.amount<=0 ||
                    (ev.damage_kind!=int(DamageKind::NORMAL) && ev.damage_kind!=int(DamageKind::ATTRIBUTE)))return;
                b->getPet(s).soulmark_storage.erase(255901);
            },WatcherScope::TEAM,0,id);
    Effect e(id,0,s,-1,EffectArgs(std::vector<int>{s}),chaos);
    auto st=State::BATTLE_FIRST_MOVE_RIGHT;
    auto ce=std::make_unique<ContinuousEffect>(e,st,s,-1,c->roundCount);
    ce->scope_=EffectScope::TEAM;
    ce->source_id_=id;
    c->register_skill_effect(st,s,std::move(ce));
}
}
CARRY_EFFECT(2559,eye)
