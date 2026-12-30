// effect_icon 2552，词条 577 / 578。回合开始按实际主位给面板，换位不重复登场。
#include "common.h"
#include "add02_water.h"
#include "../gaia_wudao_runtime.h"
#include "../add20_rong.h"
#include <primitives/battle_primitives.h>
namespace {
using namespace rong20;
using N=NumericalPropertyIndex;
bool active(BattleContext* c,int s){return c->getPet(s).soulMark.id==2552&&c->getPet(s).hp>0;}
EffectResult setup(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner,k=c->find_mark_in_roster(s,2552);
    if(k<0)return EffectResult::kOk;
    auto& host=c->seerRobot[s].elfPets[k];
    host.soulmark_storage[role]=c->on_stage[s]==k?1:2;
    //
    g_core->register_death_interceptor(c,DeathInterceptor{2552,s,true,
        [s,k](BattleContext* b,int side,int slot,int,DefeatCause){
            if(side!=s||slot!=k||b->is_vanished(s,k))return false;
            auto& p=b->seerRobot[s].elfPets[k];
            if(!paired(p))return false;
            //
            const int earned=any_int_or(p.on_stage_storage[total])/300;
            exchange(p,true);
            if(earned>0)p.on_stage_storage[total]=earned*300;
            return p.hp>0;
        }});
    // 2586 只折回减伤区间的净削减，保留锁伤、免伤和挡伤。
    c->register_default_damage_effect(DamagePhase::REDUCE_FLAT,s,DamageEffectCategory::AMP,
        [s](BattleContext* b,int){
            auto& p=b->getPet(s);
            if(b->resolvedDamage.attackerId==s&&any_int_or(p.on_stage_storage[attackStamp],-1)==b->roundCount)
                p.on_stage_storage[beforeReduction]=b->resolvedDamage.final;
        },BattleCallbackCopy::Audited);
    c->register_default_damage_effect(DamagePhase::REDUCE_END,s,DamageEffectCategory::AMP,
        [s](BattleContext* b,int){
            auto& p=b->getPet(s);
            auto& d=b->resolvedDamage;
            if(d.attackerId!=s||any_int_or(p.on_stage_storage[attackStamp],-1)!=b->roundCount)return;
            int loss=std::max(0,any_int_or(p.on_stage_storage[beforeReduction])-d.final);
            d.final+=loss*any_int_or(p.on_stage_storage[ignorePct])/100;
            p.on_stage_storage.erase(attackStamp);
        },BattleCallbackCopy::Audited);
    c->register_default_damage_effect(DamagePhase::FINAL_CORRECT,s,DamageEffectCategory::BLOCK,
        [s](BattleContext* b,int){
            if(!active(b,s))return;
            auto& d=b->resolvedDamage;
            auto& p=b->getPet(s);
            if((d.defenderId==s&&d.isCrit&&paired(p))||(d.attackerId==s&&!axe(p)&&
                any_int_or(p.on_stage_storage[execution],-1)==b->roundCount))d.final=0;
        });
    c->event_center_.register_watcher(EventType::EVENT_TAKE_DAMAGE,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            auto& p=b->getPet(s);
            if(p.soulMark.id!=2552 || axe(p))return;
            //
            // 御主即使已归零也要返穿盾后完整红伤，不能按余血截断。
            if(e.target==s && e.actor==1-s && e.damage_kind==int(DamageKind::NORMAL)){
                if(e.lethal_damage && paired(p)){
                    const auto& hit=b->last_landed_hit[s][b->on_stage[s]];
                    if(hit.valid && hit.round==b->roundCount && hit.actor==e.actor &&
                       hit.state==e.state && hit.kind==e.damage_kind)
                        g_core->deal_true_damage(b,1-s,hit.amount,s);
                }else if(p.hp>0){
                    g_core->deal_true_damage(b,1-s,e.amount,s);
                }
                return;
            }
            if(e.actor==s&&e.target==1-s&&paired(p)){
                //
                auto& damage=p.on_stage_storage[total];
                damage=any_int_or(damage)+e.amount;
            }
        },WatcherScope::TEAM,0,2552,BattleCallbackCopy::Audited);
    return EffectResult::kOk;
}
EffectResult enter(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner;auto& p=c->getPet(s);
    // 回放时对手后排首次公开，开局没有这只，故尚未装过副位/反伤。
    //
    if(!get(p,role)){
        setup(c,a);
        p.soulmark_storage[role]=2;
    }
    p.soulmark_storage[entries]=get(p,entries)+1;
    if(axe(p)&&paired(p)){
        for(int i:{s,1-s})g_core->dispel_active_anomalies(c,i);
        p.on_stage_storage[giftEnd]=c->roundCount+2;
        c->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),0,2,0,true,EffectScope::ON_STAGE,0,2552);
    }
    return EffectResult::kOk;
}
EffectResult priority(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner;auto& p=c->getPet(s);
    if(get(c->getPet(1-s),chain)>0)
        c->grant_immunity(1-s,ImmunityType::HEAL_BLOCK,coverage_all(),0,1,0,false,
                          EffectScope::ON_STAGE,0,578);
    if(any_int_or(p.on_stage_storage[giftEnd])>c->roundCount)c->ws.preemptive_level[s]+=2;
    c->ws.battle_attrs[s][axe(p)?N::PHYSICAL_ATTACK:N::SPEED]+=100;
    int i=c->roundChoice[s][1];
    if(c->roundChoice[s][0]==1&&i>=0&&i<5&&p.skills[i].type!=SkillType::Attribute){
        c->ws.ignore_shield[s]=paired(p)||c->ws.ignore_shield[s];
        if(axe(p)){++c->ws.preemptive_level[s];c->ws.damage_add_pct[s]+=50;}
    }
    return EffectResult::kOk;
}
EffectResult attack(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner,t=1-s;
    auto& p=c->getPet(s);
    if(c->ws.skill_type_view[s]==int(SkillType::Attribute))return EffectResult::kOk;
    apply_order(c,s);
    if(get(p,typeLeft)>0){
        p.soulmark_storage[typeLeft]=get(p,typeLeft)-1;
        // 2581 只改克制。初伤会读取 restraint_view；写威力会让未命中也打伤害，
        // 并让 38566 本次就吃到双倍吸强（D71-1-0- 第三回合）。
    }
    int count=any_int_or(p.on_stage_storage[ignoreLeft]);
    if(count>0){
        p.on_stage_storage[ignoreLeft]=count-1;
        p.on_stage_storage[attackStamp]=c->roundCount;
    }
    return EffectResult::kOk;
}
EffectResult after(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner,t=1-s;
    if(c->skill_use_seq[s]<=c->ws.skill_use_seq_round_start[s]||
       c->ws.skill_type_view[s]==int(SkillType::Attribute))return EffectResult::kOk;
    auto& p=c->getPet(t);
    for(int i=0;i<6;++i){
        auto& bench=c->seerRobot[t].elfPets[i];
        if(i!=c->on_stage[t]&&bench.hp>0&&get(bench,chain))
            g_core->deal_off_field_true_damage(c,t,i,bench.numericalBase[N::HP]/8,s,1);  //
    }
    // 2552 是命中后挂讨，577 到攻击技能结束才看讨。
    //
    // 2583 在更早的技能效果阶段，只看本次命中前的讨、连诛。
    const bool hit=c->ws.skill_exec_result[s]==SkillExecResult::HIT;
    if(paired(c->getPet(s))&&hit) {
        p.on_stage_storage[verdict]=1;
        //
        // 并不要求已耗用支援次数或羽片。新连诛从下次使用攻击技起扣血。
        for(int i=0;i<6;++i) {
            auto& ally=c->seerRobot[t].elfPets[i];
            if(i==c->on_stage[t]||ally.hp<=0||c->is_vanished(t,i))continue;
            const int mark=ally.soulMark.id;
            const bool support=ally.id==4706&&(mark==2291||mark==2344);
            const bool feather=ally.id==4732&&mark==2346;
            if(!support&&!feather)continue;
            // 水印查询也会登记指定，先确认确有场下来源。
            if(c->block_offstage_to_onstage||gaia_bench_target_locked(c,t)||add02_water_blocks(c,t,t))break;
            ally.soulmark_storage[chain]=1;
        }
    }
    if(hit&&p.hp>0&&any_int_or(p.on_stage_storage[verdict])&&c->ws.round_taken_attack_damage[t]==0)
        g_core->deal_pink_damage(c,t,50,DamageKind::PERCENT,s);
    if(c->find_mark_in_roster(s,903)<0)
        for(const auto& star:c->extra_spirits[s])
            if(star.source_effect_id==2584&&star.state!=ExtraSpiritState::VANISHED){
                g_core->heal_amount(c,s,c->getPet(s).numericalBase[N::HP]/(paired(c->getPet(s))?4:8));
                break;
            }
    return EffectResult::kOk;
}
EffectResult end(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner;auto& p=c->getPet(s);
    int damage=any_int_or(p.on_stage_storage[total]);
    int n=damage/300;
    if(n>0){
        p.on_stage_storage[total]=damage%300;
        std::vector<int> pool;
        for(int i=0;i<kOfficialAbnormalStatusSlotCount;++i){
            auto status=static_cast<AbnormalStatusId>(i);
            // 84 异常状态与能力表：3 是“寄生对手”标志，并非控制。
            if(status!=AbnormalStatusId::ParasitizeOpponent&&is_control_abnormal_status(status)&&
               !is_restriction_abnormal_status(status))pool.push_back(i);
        }
        g_core->attach_random_anomalies(c,1-s,pool,n,100,s,ChanceSource::SoulMark);
    }
    return EffectResult::kOk;
}
}
SOUL_PROGRAM(2552,{
    SOUL_NODE(State::OPERATION_ENTER_EXIT_STAGE,&setup,true,false,SoulScope::ROSTER,true),
    SOUL_NODE(State::OPERATION_ENTER_EXIT_STAGE,&enter,false,false,SoulScope::STAGE,true),
    SOUL_NODE(State::BATTLE_FIRST_MOVE_RIGHT,&priority,false,false,SoulScope::STAGE,true),
    SOUL_NODE(State::BATTLE_FIRST_SKILL_EFFECT,&attack,false,false,SoulScope::STAGE,true),
    SOUL_NODE(State::BATTLE_SECOND_SKILL_EFFECT,&attack,false,false,SoulScope::STAGE,true),
    SOUL_NODE(State::BATTLE_FIRST_AFTER_ACTION,&after,false,false,SoulScope::STAGE,true),
    SOUL_NODE(State::BATTLE_SECOND_AFTER_ACTION,&after,false,false,SoulScope::STAGE,true),
    SOUL_NODE(State::BATTLE_ROUND_REDUCTION_NEW_ROUND_END,&end,false,false,SoulScope::STAGE,true)
})
