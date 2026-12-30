// effect_icon 1863 / 2257，出手前分开处理双方；失效只放宽下一轮类型门。
#include "add12_common.h"
STATE_DISPLAY(2257010,"幽蝶减先制轮0","int")
STATE_DISPLAY(2257011,"幽蝶减先制轮1","int")
STATE_DISPLAY(2257020,"幽蝶无条件轮0","int")
STATE_DISPLAY(2257021,"幽蝶无条件轮1","int")
namespace {
using namespace add12;
EffectResult priority(BattleContext* c,const SoulNodeArgs& a){
    if(a.host_slot!=c->on_stage[a.owner] || !onstage_has_soul_mark(c,a.owner,2257))return EffectResult::kOk;
    if(read(c,2257010+a.owner)==c->roundCount)c->ws.preemptive_level[a.opp]-=row(c,a.owner).at(6);
    return EffectResult::kOk;
}
EffectResult defend(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],o=1-s;
    auto& r=row(c,s);
    if(c->getPet(s).soulMark.id==2257){
        if(attack(c,o)){
            int x=c->getPet(s).hp,y=c->getPet(o).hp;
            c->ws.dodge_rate[s]+=r.at(x<y?2:1)/100.f;
            for(int& v:c->ws.damage_reduce_add[s])if(!v){v=r.at(x>y?3:0);break;}
        }
        return EffectResult::kOk;
    }
    return EffectResult::kOk;
}
EffectResult arm(BattleContext* c,const SoulNodeArgs& a){
    if(a.host_slot!=c->on_stage[a.owner] || !onstage_has_soul_mark(c,a.owner,2257))return EffectResult::kOk;
    for(auto st:{State::BATTLE_FIRST_BEFORE_SKILL_HIT,State::BATTLE_SECOND_BEFORE_SKILL_HIT}){
        Effect e(2257,0,a.opp,-1,EffectArgs(std::vector<int>{a.owner}),defend);
        c->register_soulmark_effect(st,a.opp,std::make_unique<ContinuousEffect>(e,st,a.opp,1,c->roundCount));
    }
    return EffectResult::kOk;
}
EffectResult butterfly(BattleContext* c,const SoulNodeArgs& a){
    if(a.host_slot!=c->on_stage[a.owner] || !onstage_has_soul_mark(c,a.owner,2257))return EffectResult::kOk;
    int s=a.owner,o=1-s;
    auto& r=row(c,s);
    int pool[]={0,1,2,3,4,5};
    for(int i=0;i<r.at(4);i++){
        std::swap(pool[i],pool[choose_soul_range(*c,2257,i,s,s,i,5)]);
        g_core->stat_change(c,s,pool[i],r.at(5));
    }
    bool both=read(c,2257020+s)==c->roundCount;
    if(attack(c,s)||both)for(int i:{0,4})g_core->stat_change(c,s,i,r.at(5));
    if(!attack(c,s)||both)c->plugin_storage[2257010+s]=c->roundCount+1;
    return EffectResult::kOk;
}
EffectResult invalid(BattleContext* c,const SoulNodeArgs& a){
    if(a.host_slot!=c->on_stage[a.owner] || !onstage_has_soul_mark(c,a.owner,2257))return EffectResult::kOk;
    if(acting(c,a.owner)&&c->ws.skill_exec_result[a.owner]==SkillExecResult::SKILL_INVALID)
        c->plugin_storage[2257020+a.owner]=c->roundCount+1;
    return EffectResult::kOk;
}
}
SOUL_PROGRAM(2257,{ADD12_NODE(BATTLE_ROUND_START,arm),ADD12_NODE(BATTLE_FIRST_MOVE_RIGHT,priority),ADD12_USE(butterfly),ADD12_AFTER(invalid)})
