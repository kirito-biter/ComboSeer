// effect_info 1553、1812、1813。实战回归 15401，均按效果号处理全部载体。
#include "limited_skill.h"
#include "add09_carrier.h"
#include "../absorb.h"
#include "../swarm66E_field.h"
namespace {
constexpr auto ok=EffectResult::kOk;
void after(BattleContext* ctx,int s,int id,std::vector<int> args,EffectFn fn){
    State st=ctx->is_second_mover(s)?State::BATTLE_SECOND_AFTER_ACTION:State::BATTLE_FIRST_AFTER_ACTION;
    Effect fx(id,0,s,1,EffectArgs(std::move(args)),fn);
    auto ce=std::make_unique<ContinuousEffect>(fx,st,s,1,ctx->roundCount);
    ce->once_=true;
    ctx->register_skill_effect(st,s,std::move(ce));
}
EffectResult extra(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=4&&a.int_args[2]>0,1553,a,"体力分母、红伤比例");
    const int* v=a.int_args;
    if(ctx->getPet(v[0]).hp>max_hp_of(ctx,v[0])/v[2])
        after(ctx,v[0],1553,{v[0],v[1],v[3]},[](BattleContext* b,const EffectArgs& x){
            int n=b->resolvedDamage.final*x.int_args[2]/100;
            if(n>0)g_core->deal_pink_damage(b,x.int_args[1],n,DamageKind::PERCENT_VALUE,x.int_args[0]);
            return ok;
        });
    return ok;
}
constexpr int legacy=181201;
EffectResult relay(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=2,1812,a,"使用方");
    const int s=a.int_args[0];
    limited_skill::watch(ctx,s,1812,EventType::EVENT_ENTER_STAGE,WatcherScope::TEAM,0,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.actor!=s)return false;
            add_mark(b->getPet(s).marks,legacy,"幻梦芳逝",1);
            auto st=State::BATTLE_FIRST_MOVE_RIGHT;
            Effect fx(1812,0,s,-1,EffectArgs(std::vector<int>{s}),[](BattleContext* ctx,const EffectArgs& x){
                int side=x.int_args[0];
                if(used_skill_this_round(ctx,side)&&has_mark(ctx->getPet(side).marks,legacy)){
                    // Fight Lab conditional-crit-priority.mjs，didoSelfKO 必先等级 6。
                    ctx->ws.guaranteed_first[side]=std::max(6,ctx->ws.guaranteed_first[side]);
                    ctx->ws.must_hit_grant[side]=true;
                }
                return ok;
            });
            auto ce=std::make_unique<ContinuousEffect>(fx,st,s,-1,b->roundCount);
            b->register_skill_effect(st,s,std::move(ce));
            limited_skill::watch(b,s,1812,EventType::EVENT_SKILL_USED,WatcherScope::ON_STAGE,0,
                [s](BattleContext* ctx,const BattleEvent& ev){
                    if(ev.actor!=s)return false;
                    remove_mark(ctx->getPet(s).marks,legacy);
                    return true;
                });
            limited_skill::watch(b,s,legacy,EventType::EVENT_ENTER_STAGE,WatcherScope::TEAM,0,
                [s,slot=b->on_stage[s]](BattleContext* ctx,const BattleEvent& ev){
                    if(ev.actor!=s)return false;
                    remove_mark(ctx->seerRobot[s].elfPets[slot].marks,legacy);
                    return true;
                });
            return true;
        });
    ctx->getPet(s).hp=0;
    g_core->defeat_pet(ctx,s,ctx->on_stage[s],1-s,DefeatCause::HP_CONSUME);
    return ok;
}
EffectResult switch_field(BattleContext* ctx,const EffectArgs& a){
    using namespace dido66;
    EFFECT_ARG_GUARD(a.int_count>=8,1813,a,"盾、罩、吸取、舞台回合、恢复比例、泳馆回合");
    const int* v=a.int_args;
    int s=v[0];
    auto& p=ctx->getPet(s);
    bool lit=has_mark(p.marks,stage);
    p.shield_bank_.add(0,v[2]*(lit?1:2),1813,0);
    p.hood_bank_.add(0,v[3]*(lit?2:1),1813,0);
    p.on_stage_storage[next]=lit?pool:stage;
    p.on_stage_storage[duration]=lit?v[7]:v[5];
    if(!lit)absorb_hp::take(ctx,s,v[1],v[4],DamageKind::FIXED);
    else after(ctx,s,1813,{s,v[6]},[](BattleContext* b,const EffectArgs& x){
        int n=b->resolvedDamage.final*x.int_args[1]/100;
        if(n>0)g_core->heal_amount(b,x.int_args[0],n);
        return ok;
    });
    return ok;
}
SKILL_EFFECT(1553,extra)
SKILL_EFFECT(1812,relay)
SKILL_EFFECT(1813,switch_field)
}
