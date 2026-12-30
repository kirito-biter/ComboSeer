// effect_info 2201/1349/2202；合系按携带的两项分别计数。场景 11200。
#include "common.h"
namespace {
int balance(const ElfPet& p){
    int diff=0;
    for(const auto& s:p.skills){
        // skill_types.cn 包含光，技能静态栏首槽为组合 ID。
        for(int id:{12,31,44,49,52,59,64,68,69,102,130,131})
            if(s.element[0]==id||s.element[1]==id){diff++;break;}
        // skill_types.cn 包含暗影，技能静态栏首槽为组合 ID。
        for(int id:{13,23,25,36,42,45,48,50,55,56,69,85,92,97,101})
            if(s.element[0]==id||s.element[1]==id){diff--;break;}
    }
    return diff;
}
EffectResult veil(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0], d=balance(c->getPet(s));
    if(d) g_core->apply_anomaly_checked(c,1-s,d>0?7:6,random_anomaly_duration(),s,a.int_args[2],ChanceSource::Skill);
    return EffectResult::kOk;
}
EffectResult dream(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    for(int i=0;i<6;i++) if(c->ability_levels[s][i]>0){
        if(roll_skill_percent(*c,1349,0,s,s,80)) c->crit_happened[s]=true;
        break;
    }
    return EffectResult::kOk;
}
EffectResult flower(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],d=balance(c->getPet(s));
    if(d>=0)c->crit_happened[s]=true;
    if(d<=0)g_core->drain_hp(c,s,1-s,a.int_args[2]);
    return EffectResult::kOk;
}
}
SKILL_EFFECT(2201,veil)
SKILL_EFFECT(1349,dream)
SKILL_EFFECT(2202,flower)
