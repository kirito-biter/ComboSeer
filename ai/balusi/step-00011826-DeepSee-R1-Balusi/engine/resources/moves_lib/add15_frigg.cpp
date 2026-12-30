// effect_info 1520/1521、1964/1965。选择路由见 add15_selection.sql，回归 11503。
#include "limited_skill.h"
namespace {
EffectResult priority(BattleContext* ctx,const EffectArgs& a){
    auto x=a.int_args;
    if(ctx->roundChoice[x[0]][0]==1&&selected_skill_is_attack(ctx,x[0])==bool(x[1]))
        ctx->ws.preemptive_level[x[0]]+=x[2];
    return EffectResult::kOk;
}
template<int id> EffectResult marriage(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(ctx&&a.int_count>=4&&a.int_args[2]>0,id,a,"owner target denom bonus");
    constexpr bool male=id==1520;
    auto x=a.int_args;
    int s=x[0],f=1-s;
    if(ctx->getPet(f).gender!=(male?Gender::MALE:Gender::FEMALE))return EffectResult::kOk;
    int n=ctx->getPet(s).numericalBase[NumericalPropertyIndex::HP]/x[2];
    if(male)g_core->deal_pink_damage(ctx,f,n,DamageKind::PERCENT_VALUE,s);
    else g_core->heal_amount(ctx,s,n);
    register_next_rounds_effect(ctx,State::BATTLE_FIRST_MOVE_RIGHT,s,id,1,{s,male,x[3]},priority);
    return EffectResult::kOk;
}
bool victorious(const ElfPet& p){
    for(auto& m:p.marks)if(m.name=="凯旋预言")return true;
    return false;
}
EffectResult mist(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(ctx&&a.int_count>=2,1964,a,"owner target");
    int s=a.int_args[0];
    if(victorious(ctx->getPet(s)))++ctx->ws.preemptive_level[s];
    return EffectResult::kOk;
}
EffectResult eyes(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(ctx&&a.int_count>=3,1965,a,"owner target pct");
    int s=a.int_args[0],loss=0;
    for(auto& p:ctx->seerRobot[s].elfPets)
        if(p.hp>0)loss+=std::max(0,p.numericalBase[NumericalPropertyIndex::HP]-p.hp);
    int n=loss*a.int_args[2]/100;
    if(!victorious(ctx->getPet(s)))g_core->deal_pink_damage(ctx,1-s,n,DamageKind::PERCENT_VALUE,s);
    else{
        limited_skill::watch(ctx,s,1965,EventType::EVENT_OPPONENT_DEFEATED,WatcherScope::ON_STAGE,1,
            [s](BattleContext* c,const BattleEvent& e){
                if(e.actor!=s)return false;
                auto& party=c->seerRobot[s].elfPets;
                int k=-1;
                for(int i=0;i<6;i++)if(i!=c->on_stage[s]&&party[i].hp>0&&
                    (k<0||party[i].hp<party[k].hp))k=i;
                if(k>=0){
                    party[k].hp=party[k].numericalBase[NumericalPropertyIndex::HP];
                    for(int j=0;j<5;j++)g_core->pp_restore_slot(c,s,k,j);
                }
                return true;
            });
        g_core->deal_true_damage(ctx,1-s,n,s);
    }
    return EffectResult::kOk;
}
}
EffectResult maleSong(BattleContext* c,const EffectArgs& a){return marriage<1520>(c,a);}
SKILL_EFFECT(1520,maleSong)
EffectResult femaleSong(BattleContext* c,const EffectArgs& a){return marriage<1521>(c,a);}
SKILL_EFFECT(1521,femaleSong)
SKILL_EFFECT(1964,mist)
SKILL_EFFECT(1965,eyes)
