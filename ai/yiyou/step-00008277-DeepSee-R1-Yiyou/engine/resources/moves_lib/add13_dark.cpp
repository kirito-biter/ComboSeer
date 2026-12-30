// 1501–1505、2138–2141。依据 effect_info 与 https://wiki.biligame.com/seer/精灵:3941
#include "common.h"
#include "../add13_drain.h"
#include "../add13_dark.h"
namespace {
using namespace dark13;
template<int id> EffectResult darkSkill(BattleContext* c,const EffectArgs& a){
    const int s=a.int_args[0],t=1-s;
    auto& me=c->getPet(s);
    auto& foe=c->getPet(t);
    bool planted=has_mark(foe.marks,seed);
    int level=count(foe,cause);
    if constexpr(id==1501){
        if(!planted)add_mark(foe.marks,seed,"黑暗之种");
    }else if constexpr(id==1502){
        if(planted)++c->ws.preemptive_level[s];
    }else if constexpr(id==1503){
        if(planted){
            remove_mark(foe.marks,seed);
            g_core->fixed_damage(c,t,choose_skill_range(*c,id,0,s,t,1,500));
        }
    }else if constexpr(id==1504){
        g_core->apply_anomaly_checked(c,t,23,random_anomaly_duration(),s,planted?80:40,ChanceSource::Skill);
    }else if constexpr(id==1505){
        if(planted)g_core->fixed_damage(c,t,count(foe,seed)>=5?400:200);
    }else if constexpr(id==2138){
        if(level==5){
            healPenalty(c,t,false);
            remove_mark(foe.marks,cause);
            harvest(me);
        }else if(!level)add_mark(foe.marks,cause,"晦暗之因",1);
    }else if constexpr(id==2139){
        c->ws.damage_add_pct[s]+=a.int_args[2]*count(me,root);
        g_core->apply_anomaly_checked(c,t,level?23:6,random_anomaly_duration(),s,100,ChanceSource::Skill);
    }else if constexpr(id==2140){
        const int before=foe.hp;
        add13::drainPercent(c,s,max_hp_of(c,t)*(a.int_args[2]+level*a.int_args[3])/100);
        if(foe.hp>=before)c->rule_center_.grant_switch_lock(s,id,t,a.int_args[4],
            c->roundCount+1,EffectScope::ON_STAGE,c->round_effect_valid_id[s]);
    }else if constexpr(id==2141){
        // 同招吸取可能已致死；死亡漏斗在插件之后才投递击败事件。
        if(level)me.on_stage_storage[id]=c->roundCount;
    }
    return EffectResult::kOk;
}
}
namespace { EffectResult dark1501(BattleContext* c,const EffectArgs& a){return darkSkill<1501>(c,a);} }
SKILL_EFFECT(1501,dark1501)
namespace { EffectResult dark1502(BattleContext* c,const EffectArgs& a){return darkSkill<1502>(c,a);} }
SKILL_EFFECT(1502,dark1502)
namespace { EffectResult dark1503(BattleContext* c,const EffectArgs& a){return darkSkill<1503>(c,a);} }
SKILL_EFFECT(1503,dark1503)
namespace { EffectResult dark1504(BattleContext* c,const EffectArgs& a){return darkSkill<1504>(c,a);} }
SKILL_EFFECT(1504,dark1504)
namespace { EffectResult dark1505(BattleContext* c,const EffectArgs& a){return darkSkill<1505>(c,a);} }
SKILL_EFFECT(1505,dark1505)
namespace { EffectResult dark2138(BattleContext* c,const EffectArgs& a){return darkSkill<2138>(c,a);} }
SKILL_EFFECT(2138,dark2138)
namespace { EffectResult dark2139(BattleContext* c,const EffectArgs& a){return darkSkill<2139>(c,a);} }
SKILL_EFFECT(2139,dark2139)
namespace { EffectResult dark2140(BattleContext* c,const EffectArgs& a){return darkSkill<2140>(c,a);} }
SKILL_EFFECT(2140,dark2140)
namespace { EffectResult dark2141(BattleContext* c,const EffectArgs& a){return darkSkill<2141>(c,a);} }
SKILL_EFFECT(2141,dark2141)
