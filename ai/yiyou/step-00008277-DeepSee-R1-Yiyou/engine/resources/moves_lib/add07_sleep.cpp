// effect_info 2441/2193/2445/2461, moves 29330. See scenario 10702.
#include "use_window.h"
#include "add09_carrier.h"
#include "../absorb.h"
namespace {
bool boosted(BattleContext* ctx,int s){
    for(int i=0;i<6;++i)if(ctx->ability_levels[s][i]>0)return true;
    return false;
}
bool landed(ApplyAnomalyResult r){
    return anomaly_triggered(r);
}
EffectResult mirror(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0];
    auto& mem=ctx->getPet(s).on_stage_storage;
    if(ctx->is_boss_challenge || !ctx->getPet(s).soulmark_storage.count(244100) || mem.count(244100))return EffectResult::kOk;
    mem[244100]=true;
    ctx->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),(1ULL<<7)|(1ULL<<8),0,2441,false,
                      EffectScope::ON_STAGE,0,2441);
    ctx->event_center_.register_watcher(EventType::EVENT_ANOMALY_IMMUNED,s,ctx->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            // T09：自睡只免疫，外来的睡眠与疲惫才反弹。
            if(e.target!=s || e.actor!=1-s || (e.amount!=7 && e.amount!=8))return;
            auto& m=b->getPet(s).on_stage_storage;
            if(m.count(244102) && any_int_or(m.at(244102))==b->roundCount)return;
            m[244102]=b->roundCount;
            if(landed(g_core->apply_anomaly_checked(b,1-s,e.amount,random_anomaly_duration(),s,100,ChanceSource::Skill)))
                m[244101]=true;
        },WatcherScope::ON_STAGE,ctx->watcher_valid_id[s],2441);
    return EffectResult::kOk;
}
//
void carrySleep(BattleContext* c,int s,int i,int id){
    for(auto& p:c->seerRobot[s].elfPets)
        for(const auto& rec:p.skills[i].rawEffectRecords)
            if(rec.effect_id==id)p.soulmark_storage[244100]=true;
    auto st=State::BATTLE_ROUND_START;
    Effect effect(id,0,s,-1,EffectArgs(std::vector<int>{s}),mirror);
    auto ce=std::make_unique<ContinuousEffect>(effect,st,s,-1,c->roundCount);
    ce->scope_=EffectScope::TEAM;
    ce->source_id_=id;
    c->register_skill_effect(st,s,std::move(ce));
    c->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.actor==s)mirror(b,EffectArgs(std::vector<int>{s}));
        },WatcherScope::TEAM,0,id);
}
EffectResult raise(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0];
    constexpr int order[]={0,2,1,3,4,5};
    if(executed_skill_this_round(ctx,s))
        for(int i=0;i<6;++i)g_core->stat_change(ctx,s,order[i],a.int_args[2+i]);
    return EffectResult::kOk;
}
//
bool dreamCast(BattleContext* c,int s){
    int i=c->executing_skill_slot(s);
    return i>=0 && i<5 && c->getPet(s).skills[i].id==29330;
}
void dreamWindow(BattleContext* c,State st,int s,int id,int turns,std::vector<int> args,EffectFn tick){
    Effect e(id,0,s,turns,EffectArgs(std::move(args)),tick);
    auto window=std::make_unique<ContinuousEffect>(e,st,s,turns,c->roundCount);
    window->source_id_=id;
    c->register_skill_effect(st,s,std::move(window));
}
EffectResult berserk(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=13,2193,a,"11 params");
    int s=a.int_args[0];
    const int* p=a.int_args+2;
    if(dreamCast(ctx,s) && boosted(ctx,s))return EffectResult::kOk;
    if(!boosted(ctx,s) && landed(g_core->apply_anomaly_checked(ctx,1-s,p[1],random_anomaly_duration(),s,p[0],ChanceSource::Skill))){
        int actor=p[3]?1-s:s;
        for(auto st:{State::BATTLE_FIRST_ACTION_END,State::BATTLE_SECOND_ACTION_END}){
            std::vector<int> args{actor,1-actor,p[4],p[5],p[6],p[7],p[8],p[9]};
            if(dreamCast(ctx,s))dreamWindow(ctx,st,actor,2193,p[2],args,raise);
            else register_use_window<raise>(ctx,st,actor,2193,p[2],args);
        }
    }else ctx->grant_skill_invalid(s,1-s,-1,2193,SealKind::SEAL_ATTRIBUTE,0,p[10],true);
    return EffectResult::kOk;
}
EffectResult selfSleep(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=5,2445,a,"chance,status,turns");
    int s=a.int_args[0];
    if(!boosted(ctx,s))return EffectResult::kOk;
    if(!landed(g_core->apply_anomaly_checked(ctx,s,a.int_args[3],random_anomaly_duration(),s,a.int_args[2],ChanceSource::Skill)))
        ctx->grant_immunity(s,ImmunityType::STAT_CLEAR,coverage_all(),0,a.int_args[4],2445,false,EffectScope::ON_STAGE,0,2445,
                          ImmunityTier::Modern);
    return EffectResult::kOk;
}
EffectResult drainTick(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0];
    auto& store=ctx->getPet(s).on_stage_storage;
    if(!store.count(246100) || any_int_or(store.at(246100))!=ctx->roundCount){
        store[246100]=ctx->roundCount;
        int amount=max_hp_of(ctx,1-s)*(boosted(ctx,s)?1:2)/a.int_args[2];
        absorb_hp::take(ctx,s,1-s,amount,DamageKind::PERCENT_VALUE);
    }
    return EffectResult::kOk;
}
EffectResult drain(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=4 && a.int_args[3]>0,2461,a,"turns,divisor");
    int s=a.int_args[0];
    const bool dream=dreamCast(ctx,s);
    const std::vector<int> args{s,1-s,a.int_args[3],int(dream)};
    if(dream || !ctx->is_second_mover(s))drainTick(ctx,EffectArgs(args));
    for(auto st:{State::BATTLE_FIRST_BEFORE_SKILL_HIT,State::BATTLE_SECOND_BEFORE_SKILL_HIT}){
        if(dream)dreamWindow(ctx,st,s,2461,a.int_args[2],args,drainTick);
        else register_use_window<drainTick>(ctx,st,s,2461,a.int_args[2],args);
    }
    return EffectResult::kOk;
}
}
CARRY_EFFECT(2441,carrySleep)
SKILL_EFFECT(2193,berserk)
SKILL_EFFECT(2445,selfSleep)
SKILL_EFFECT(2461,drain)
