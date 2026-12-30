// 1412、2395、2393、2388、2394。DES 450 的两种触发共享一张封属票。
#include "common.h"
#include "../add08_common.h"
namespace {
using namespace add08;
EffectResult first(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0];
    if(ctx->getPet(s).hp<300)ctx->ws.guaranteed_first[s]=std::max(1,ctx->ws.guaranteed_first[s]);
    return EffectResult::kOk;
}
EffectResult rune(BattleContext*,const EffectArgs&);
void carry(BattleContext* ctx,int s,int i,int id){
    for(auto& p:ctx->seerRobot[s].elfPets){
        for(const auto& rec:p.skills[i].rawEffectRecords){
            if(rec.effect_id!=id)continue;
            p.soulmark_storage[2395001]=1;
            // 2395 点名符文锁链。仅改该携带者的这一招，普通反馈与队友不变。
            for(auto& skill:p.skills)if(skill.id==22193)
                for(auto& [result,nodes]:skill.effectBranches)
                    for(auto& node:nodes)if(node.effect.id==34)node.effect.logic=rune;
        }
    }
}
EffectResult ancient(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=5,2388,a,"耗血、最大体力比例、系别");
    int s=a.int_args[0],element[2]={a.int_args[4],0};
    g_core->dispel_active_anomalies(ctx,s);
    auto& hp=ctx->getPet(s).hp;
    hp-=hp*a.int_args[2]/100;
    g_core->deal_attribute_damage(ctx,1-s,max_hp_of(ctx,s)*a.int_args[3]/100,element,s);
    return EffectResult::kOk;
}
bool active(BattleContext* ctx,const RuleTicket& r){
    return !ctx->rule_center_.is_expired(r,ctx->roundCount)&&
        (!r.is_round_type()||ctx->roundCount>=r.register_round-int(r.covers_previous));
}
EffectResult amplify(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=4,2393,a,"回合、增伤");
    int s=a.int_args[0],rounds=a.int_args[2],pct=a.int_args[3];
    auto& mem=ctx->getPet(s).on_stage_storage;
    int start=ctx->round_effect_start_round(s,rounds);
    mem[2393001]=start;mem[2393002]=start+rounds;
    mem[2393003]=ctx->round_effect_valid_id[s];mem[2393004]=pct;
    if(!mem.contains(2393005)){
        mem[2393005]=1;
        // 2393 的技能伤害包含 2388 的属性伤害。属性直伤只走 BLOCK、CAP。
        auto bonus=[](BattleContext* b,int side){
            auto& d=b->resolvedDamage;
            auto& m=b->getPet(side).on_stage_storage;
            if(d.attackerId!=side||!d.isRed||b->roundCount<any_int_or(m[2393001])||
               b->roundCount>=any_int_or(m[2393002])||b->round_effect_valid_id[side]!=any_int_or(m[2393003]))return;
            int n=0;
            for(auto& r:b->rule_center_.entries())
                if(r.category==RuleCategory::SEAL&&r.subtype==int(SealKind::SEAL_ATTRIBUTE)&&active(b,r))++n;
            d.final=d.final*(100+n*any_int_or(m[2393004]))/100;
        };
        ctx->register_damage_effect(DamagePhase::AMP_EXTRA,s,DamageEffectCategory::AMP,bonus);
        ctx->register_damage_effect(DamagePhase::BLOCK,s,DamageEffectCategory::AMP,[bonus](BattleContext* b,int side){
            if(b->resolvedDamage.attribute_element[0] &&
               b->currentState!=State::BATTLE_FIRST_EXTRA_ACTION &&
               b->currentState!=State::BATTLE_SECOND_EXTRA_ACTION)bonus(b,side);
        });
    }
    return EffectResult::kOk;
}
// 只在这次攻击结束后结算，受伤事件本身不打断攻击者的技能链。
EffectResult returnHit(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0],source=a.int_args[1];
    if(ctx->watcher_valid_id[s]==source)g_core->deal_true_damage(ctx,1-s,a.int_args[2],s);
    return EffectResult::kOk;
}
void grantRune(BattleContext* b,int s){
    int grant=g_core->seal_skill(b,s,1-s,2394,true,false,0,3,true,-1,EffectScope::ON_STAGE,false,100,false);
    watch(b,s,2394,EventType::EVENT_SKILL_ARMOR_RESOLVED,[grant](BattleContext* x,const BattleEvent& ev){
        if(ev.grant_id==grant&&ev.blocked)x->rule_center_.revoke(grant);
    },4);
    watch(b,s,2394,EventType::EVENT_TAKE_DAMAGE,[s,grant](BattleContext* x,const BattleEvent& ev){
        if(ev.actor!=1-s||ev.target!=s||ev.damage_kind!=int(DamageKind::NORMAL)||ev.amount<=0)return;
        bool valid=false;
        for(auto& r:x->rule_center_.entries())if(r.source_id==grant&&active(x,r))valid=true;
        if(valid){
            x->rule_center_.revoke(grant);
            State st=x->is_second_mover(1-s)?State::BATTLE_SECOND_AFTER_ACTION:State::BATTLE_FIRST_AFTER_ACTION;
            Effect e(2394,0,1-s,1,EffectArgs(std::vector<int>{s,x->watcher_valid_id[s],ev.amount}),returnHit);
            auto ce=std::make_unique<ContinuousEffect>(e,st,1-s,1,x->roundCount);
            ce->once_=true;
            ce->scope_=EffectScope::TEAM;
            x->passive_effects.register_effect(st,1-s,std::move(ce),x->round_effect_valid_id[1-s]);
        }
    },4);
}
EffectResult rune(BattleContext* ctx,const EffectArgs& a){
    grantRune(ctx,a.int_args[0]);
    return EffectResult::kOk;
}
EffectResult invalid(BattleContext* ctx,const EffectArgs& a){
    int s=a.int_args[0];
    watch(ctx,s,2394,EventType::EVENT_SKILL_INVALID,[s](BattleContext* b,const BattleEvent& e){
        if(e.actor==s)grantRune(b,s);
    },1);
    return EffectResult::kOk;
}
}
CARRY_EFFECT(2395,carry);
SKILL_EFFECT(2394,invalid);
SKILL_EFFECT(2388,ancient);
SKILL_EFFECT(2393,amplify);
SKILL_EFFECT(1412,first);
