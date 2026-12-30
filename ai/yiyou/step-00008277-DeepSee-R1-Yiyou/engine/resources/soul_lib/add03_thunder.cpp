// effect_icon 1357，effect_des 118、119。切换事件只在接替者登场后处理。
#include "pets_a_stage.h"
#include <effects/spirit_lifecycle.h>
namespace {
using Node=const SoulNodeArgs&;
constexpr auto ok=EffectResult::kOk;
constexpr int mark=1716;
void shield(BattleContext* c,int s,bool death=false){
    // S3-2 和《时点一览》第12步：血盾进入通用加算槽，只在本次受击期间保留。
    c->register_damage_effect(DamagePhase::REDUCE_PCT,s,DamageEffectCategory::MITIGATE,
        [start=c->roundCount+int(death)](BattleContext* b,int side){
            auto& d=b->resolvedDamage;
            if(d.defenderId==side && d.isRed && !d.isDirect && d.final>0 && start==b->roundCount)
                d.reduce_general(choose_soul_range(*b,mark,0,side,side,25,50));
        });
}
EffectResult contractPriority(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],i=c->roundChoice[s][1];
    if(c->roundChoice[s][0]==1&&i>=0&&i<5&&c->getPet(s).skills[i].type!=SkillType::Attribute)
        c->ws.preemptive_level[s]+=a.int_args[1];
    return ok;
}
void contract(BattleContext* c,int s,int slot,bool death){
    auto& p=c->seerRobot[s].elfPets[slot];
    auto& v=p.soulMark.args.owned_int_args;
    int speed=p.numericalProperties[NumericalPropertyIndex::SPEED];
    // 死亡补位后要到下一轮才有首次行动。
    const int start=c->roundCount+int(death);
    c->rule_center_.grant_immune(s,int(ImmunityType::ANOMALY),coverage_all(),0,1,start,
                                 0,false,EffectScope::ON_STAGE,-1,0,mark);
    auto st=State::BATTLE_FIRST_MOVE_RIGHT;
    Effect e(mark,0,s,v.at(2),EffectArgs(std::vector<int>{s,v.at(3)}),&contractPriority);
    c->register_soulmark_effect(st,s,std::make_unique<ContinuousEffect>(e,st,s,v.at(2),start));
    c->event_center_.register_watcher(EventType::EVENT_SKILL_USED,s,start,v.at(2),false,
        [s,damage=speed*v.at(4)/100,heal=speed*v.at(6)/100](BattleContext* b,const BattleEvent& e){
            if(e.actor!=s)return;
            if(!e.used_attribute){
                g_core->deal_pink_damage(b,1-s,damage,DamageKind::PERCENT_VALUE,s);
                return;
            }
            int slots[5],n=0;
            for(int i=0;i<5;++i)if(b->getPet(1-s).skills[i].pp>0)slots[n++]=i;
            if(n)g_core->pp_zero_slot(b,1-s,slots[choose_soul_range(*b,mark,1,s,1-s,0,n-1)],s);
            g_core->heal_amount(b,s,heal);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],mark);
}
EffectResult enter(BattleContext* c,Node a){
    int s=a.owner,slot=a.host_slot;
    // 每个宿主只安装一次。切走后仅保留明文指定的接替处理。
    if(!c->getPet(s).soulmark_storage.emplace(mark,true).second)return ok;
    c->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,s,c->roundCount,0,false,
        [s,slot](BattleContext* b,const BattleEvent& ev){
            if(ev.actor!=s)return;
            bool active=ev.switch_cause==int(SwitchCause::ACTIVE);
            bool death=ev.switch_cause==int(SwitchCause::DEATH);
            if(active&&b->on_stage[s]==slot)shield(b,s);
            if((active||death)&&b->prev_on_stage_slot[s]==slot){
                contract(b,s,slot,death);
                if(death)shield(b,s,true);
            }
        },WatcherScope::TEAM,c->watcher_valid_id[s],mark);
    return ok;
}
EffectResult roundStart(BattleContext* c,Node a){
    int s=a.owner;
    if(g_core->has_active_anomaly(c,1-s,0)){
        int denom=c->getPet(s).soulMark.args.owned_int_args.at(0);
        c->event_center_.register_watcher(EventType::EVENT_HIT,s,c->roundCount,1,false,
            [s,denom](BattleContext* b,const BattleEvent& e){
                if(e.actor==s&&b->ws.skill_type_view[s]!=int(SkillType::Attribute))
                    g_core->deal_pink_damage(b,1-s,resolve_pet_max_hp(b->getPet(1-s))/denom,DamageKind::PERCENT_VALUE,s);
            },WatcherScope::ON_STAGE,c->watcher_valid_id[s],mark);
    }
    return ok;
}
EffectResult endStage(BattleContext* c,Node a){
    if(!g_core->has_active_anomaly(c,a.opp,0))
        c->getPet(a.owner).on_stage_storage[mark]=c->roundCount+1;
    return ok;
}
EffectResult priority(BattleContext* c,Node a){
    auto& p=c->getPet(a.owner);
    if(any_int_or(p.on_stage_storage[mark],-1)==c->roundCount)
        c->ws.preemptive_level[a.owner]+=p.soulMark.args.owned_int_args.at(1);
    return ok;
}
#define THUNDER(st,fn) SOUL_NODE(State::BATTLE_##st,&pets_a::on_stage<fn>,false,false,SoulScope::STAGE,true)
SOUL_PROGRAM(1716,{SOUL_NODE(State::OPERATION_ENTER_EXIT_STAGE,&pets_a::on_stage<enter>,false,false,SoulScope::STAGE,true),
                    THUNDER(ROUND_START,roundStart),THUNDER(FIRST_MOVE_RIGHT,priority),THUNDER(ROUND_END,endStage)})
#undef THUNDER
}
