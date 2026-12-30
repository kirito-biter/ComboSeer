#pragma once
#include <fsm/battleContext.h>
#include <algorithm>
namespace add19 {
inline int living(BattleContext* c,int s){
    int n=0;
    for(auto& p:c->seerRobot[s].elfPets)n+=p.hp>0;
    return n;
}
inline int count(const ElfPet& p,const std::string& name){
    for(const auto& m:p.marks)if(m.name==name)return m.count;
    return 0;
}
inline void set(ElfPet& p,const std::string& name,int n){
    if(n<=0){std::erase_if(p.marks,[&](const auto& m){return m.name==name;});return;}
    for(auto& m:p.marks)if(m.name==name){m.count=n;return;}
    // 0 是古代魂免。展示标记沿用官方 effect_des 号，技能开关沿用来源效果号。
    static const std::map<std::string,int> ids={
        {"骑士决斗",524},{"骑士决斗·落败",525},{"渐烬",527},{"天烬海",528},
        {"谋死A",582},{"谋死B",583},{"谋死C",584},{"谋死D",585},
        {"起",586},{"承",587},{"转",588},{"合",589},{"无人生还",590},
        {"渐烬·无时点",2519},{"渐烬·耗尽",2519},{"告天堂的残灰",2506}};
    p.marks.emplace_back(ids.at(name),name);
    p.marks.back().count=n;
}
inline bool duel(const ElfPet& p){return count(p,"骑士决斗")||count(p,"骑士决斗·落败");}
inline int stat(BattleContext* c,int s,int code){
    using N=NumericalPropertyIndex;
    constexpr N order[]={N::PHYSICAL_ATTACK,N::DEFENSE,N::SPECIAL_ATTACK,N::SPECIAL_DEFENSE,N::SPEED};
    return code>=0&&code<5?c->ws.getTempAbilityValue(s,order[code]):0;
}
inline const char* phases[]={"起","承","转","合","无人生还"};
inline const char* murder[]={"谋死A","谋死B","谋死C","谋死D"};
// 队伍值保存在对局中，客户端只在当前出场者身上显示一次。
inline int phase(BattleContext* c,int side){
    auto it=c->plugin_storage.find(992561100+side);
    return it==c->plugin_storage.end()?-1:any_int_or(it->second,-1);
}
inline int sea_level(BattleContext* c,int side){
    auto it=c->plugin_storage.find(992519100+side);
    return it==c->plugin_storage.end()?0:any_int_or(it->second);
}
inline void show_team(BattleContext* c,int side){
    const int i=phase(c,side),n=sea_level(c,side);
    for(auto& p:c->seerRobot[side].elfPets){
        for(auto label:phases)set(p,label,0);
        set(p,"天烬海",0);
    }
    if(i>=0&&i<5)set(c->getPet(side),phases[i],1);
    if(n)set(c->getPet(side),"天烬海",n);
}
inline void sea_change(BattleContext* c,int side,int delta){
    c->plugin_storage[992519100+side]=std::max(0,sea_level(c,side)+delta);
    show_team(c,side);
}
inline void track_team(BattleContext* c,int side){
    if(!c->plugin_storage.emplace(992519110+side,true).second)return;
    c->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,side,c->roundCount,0,false,
        [side](BattleContext* b,const BattleEvent& e){
            if(e.actor!=side)return;
            int old=b->prev_on_stage_slot[side];
            if(old>=0&&old<6)set(b->seerRobot[side].elfPets[old],"渐烬",0);
            show_team(b,side);
        },WatcherScope::TEAM,c->watcher_valid_id[side]);
    c->event_center_.register_watcher(EventType::EVENT_DEATH,side,c->roundCount,0,false,
        [side](BattleContext* b,const BattleEvent& e){
            // effect_des 528、239：只让被击败者消逝，海层数由灰蛾场下回合扣减。
            if(sea_level(b,side)>0 && e.target>=0 && e.target<2 && e.slot>=0 && e.slot<6 &&
               b->seerRobot[e.target].elfPets[e.slot].hp<=0)
                g_core->vanish_spirit(b,e.target,e.slot,side);
        },WatcherScope::TEAM,c->watcher_valid_id[side]);
}
inline int latest(const ElfPet& p){
    for(int i=3;i>=0;--i)if(count(p,murder[i]))return i;
    return -1;
}
inline void reward(BattleContext* c,int s,int i,const CoreApi* api){
    if(i==0||i==1)c->grant_immunity(s,i==0?ImmunityType::ANOMALY:ImmunityType::DAMAGE,
        coverage_all(),0,0,2561+i,false,EffectScope::TEAM,1,2561+i);
    if(i==2)api->seal_skill(c,s,1-s,2561,false,true,1,0,true,-1,EffectScope::TEAM,false,100,false);
}
}
