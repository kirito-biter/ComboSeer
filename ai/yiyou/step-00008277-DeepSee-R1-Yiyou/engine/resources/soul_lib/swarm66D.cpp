// effect_icon 1953/1718/1710. 参考 seer-fight-lab 对神兵器肯扎特 S1–4、
// 冥王·苍月影(觉) S1–2，DES 195/196。回归 15300、15302、15303。
#include "pets_a_stage.h"
#include "../moves_lib/add09_carrier.h"
#include "../swarm66D.h"

namespace {
using Node=const SoulNodeArgs&;
constexpr auto ok=EffectResult::kOk;
constexpr int boost=236901,miss=236902,extra=2096100,snapshot=2096110;
STATE_DISPLAY(236901,"肯扎特先制增伤回合","int")
STATE_DISPLAY(236902,"肯扎特战阶末断回合","int")
STATE_DISPLAY(2096195,"圣辉之羽生效回合","int")
STATE_DISPLAY(2096196,"圣雷华冠生效回合","int")
STATE_DISPLAY(2096100,"天马攻击附伤回合","int")
const auto& row(BattleContext* c,int s){return c->getPet(s).soulMark.args.owned_int_args;}
double ratio(BattleContext* c,int s){
    return g_core->restraint_multiplier(c->getPet(s).elementalAttributes.data(),
                                        c->getPet(1-s).elementalAttributes.data());
}
void protect(BattleContext* c,int s,int id){
    for(auto type:{ImmunityType::ANOMALY,ImmunityType::STAT_DROP})
        c->grant_immunity(s,type,coverage_all(),0,1,0,true,EffectScope::ON_STAGE,0,id,ImmunityTier::Ancient);
}
bool attack(BattleContext* c,int s){
    int i=c->roundChoice[s][1];
    return c->roundChoice[s][0]==1&&i>=0&&i<5&&c->getPet(s).skills[i].type!=SkillType::Attribute;
}
// 对手选择了技能还不够，必须确实进入命中判定前。EVENT_SKILL_USED 的
// 投递已晚于命中判定，所以在对方实际出手的桶中装一轮的魂印节点。
EffectResult beforeFoe(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],t=1-s;
    auto& p=c->getPet(s);
    if(p.soulMark.id!=2369||p.hp<=0||c->on_stage[s]!=a.int_args[1])return ok;
    bool success=false;
    for(int i:{2,4})success|=g_core->stat_drop(c,t,i,row(c,s).at(2),s)==StatDropResult::SUCCESS;
    if(success)p.on_stage_storage[boost]=c->roundCount+1;
    else {
        p.on_stage_storage[miss]=c->roundCount;
        if(attack(c,t))c->ws.dodge_rate[s]=1.f;
    }
    return ok;
}
EffectResult kenEnter(BattleContext* c,Node a){
    c->register_damage_effect(DamagePhase::AMP_EXTRA,a.owner,DamageEffectCategory::AMP,
        [](BattleContext* b,int s){
            auto& d=b->resolvedDamage;
            if(d.attackerId!=s||!d.isRed||d.final<=0)return;
            double k=ratio(b,1-s);
            if(k>0&&k<1)d.final=int(d.final/k);
        },EffectScope::ON_STAGE,BattleCallbackCopy::Audited);
    return ok;
}
EffectResult kenStart(BattleContext* c,Node a){
    int s=a.owner,t=1-s;
    double out=ratio(c,s),in=ratio(c,t);
    if((out>1&&in>1)||(out<1&&in<1))protect(c,s,2369);
    for(auto st:{State::BATTLE_FIRST_BEFORE_SKILL_HIT,State::BATTLE_SECOND_BEFORE_SKILL_HIT}){
        Effect e(2369,0,t,-1,EffectArgs(std::vector<int>{s,c->on_stage[s]}),beforeFoe);
        c->register_soulmark_effect(st,t,std::make_unique<ContinuousEffect>(e,st,t,1,c->roundCount));
    }
    return ok;
}
EffectResult kenOrder(BattleContext* c,Node a){
    int s=a.owner;
    if(pegasus66::active(c,s,boost)){
        c->ws.preemptive_level[s]+=row(c,s).at(3);
        c->ws.damage_add_pct[s]+=row(c,s).at(4);
    }
    return ok;
}
EffectResult kenEnd(BattleContext* c,Node a){
    int s=a.owner,t=1-s;
    if(c->getPet(s).hp<=0)return ok;
    if(ratio(c,s)>1){
        g_core->pp_reduce(c,t,row(c,s).at(0));
        g_core->pp_restore(c,s,row(c,s).at(0),false);
        g_core->heal_amount(c,s,resolve_pet_max_hp(c->getPet(s))/row(c,s).at(1));
    }
    if(pegasus66::active(c,s,miss)&&g_core->break_round_effects(c,t)==BreakResult::SUCCESS)
        g_core->dispel_active_anomalies(c,s);
    return ok;
}

EffectResult moonOrder(BattleContext* c,Node a){
    if(!g_core->has_active_anomaly(c,a.opp,15))c->ws.preemptive_level[a.owner]+=row(c,a.owner).at(0);
    return ok;
}
EffectResult moonHit(BattleContext* c,Node a){
    int s=a.owner,t=1-s;
    auto& r=row(c,s);
    if(anomaly_triggered(g_core->apply_anomaly_checked(c,t,15,random_anomaly_duration(),s,r.at(1),ChanceSource::SoulMark)))
        return ok;
    g_core->break_round_effects(c,t);
    if(c->ws.skill_type_view[s]==int(SkillType::Attribute))return ok;
    if(g_core->has_active_anomaly(c,t,15))
        g_core->deal_pink_damage(c,t,resolve_pet_max_hp(c->getPet(t))/r.at(2),DamageKind::PERCENT_VALUE,s);
    else g_core->drain_hp(c,s,t,r.at(3));
    return ok;
}

using namespace pegasus66;
EffectResult horseEnter(BattleContext* c,Node a){
    int s=a.owner;
    c->event_center_.register_watcher(EventType::EVENT_ATTACK_RESOLVED,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.actor==s&&active(b,s,extra))
                g_core->deal_pink_damage(b,1-s,resolve_pet_max_hp(b->getPet(s))/3,DamageKind::PERCENT_VALUE,s);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2096,BattleCallbackCopy::Audited);
    c->register_damage_effect(DamagePhase::BLOCK,s,DamageEffectCategory::BLOCK,
        [](BattleContext* b,int side){
            auto& hit=b->resolvedDamage;
            if(hit.defenderId!=side||!hit.isRed||hit.isDirect||hit.final<=0||!active(b,side,feather))return;
            int n=hit.final;hit.final=0;
            g_core->heal_amount(b,side,n);
        },EffectScope::ON_STAGE,BattleCallbackCopy::Audited);
    return ok;
}
EffectResult horseStart(BattleContext* c,Node a){
    int s=a.owner,t=1-s;
    auto& m=c->getPet(s).on_stage_storage;
    if(active(c,s,feather))protect(c,s,2096);
    bool up=false;
    for(int i=0;i<6;++i){
        m[snapshot+i]=int(c->ability_levels[t][i]);
        up|=c->ability_levels[s][i]>0;
    }
    if(up){
        for(int i=0;i<6;++i)g_core->stat_drop(c,t,i,1,s);
        c->ws.must_crit[s]=true;
    }else{
        for(int i=0;i<6;++i)g_core->stat_change(c,s,i,1);
        m[extra]=c->roundCount;
    }
    return ok;
}
EffectResult horseOrder(BattleContext* c,Node a){
    if(active(c,a.owner,crown)&&attack(c,a.owner))++c->ws.preemptive_level[a.owner];
    return ok;
}
EffectResult horseUse(BattleContext* c,Node a){
    if(active(c,a.owner,crown)&&attack(c,a.owner)){
        for(int i=0;i<=kOfficialAbnormalStatusMaxId;++i)
            if(g_core->has_active_anomaly(c,a.opp,i)){c->ws.damage_add_pct[a.owner]+=50;break;}
    }
    return ok;
}
EffectResult horseEnd(BattleContext* c,Node a){
    auto& p=c->getPet(a.owner);
    auto& m=p.on_stage_storage;
    if(p.hp<=0||!m.contains(snapshot))return ok;
    bool higher=false;
    for(int i=0;i<6;++i)higher|=c->ability_levels[a.opp][i]>any_int_or(m.at(snapshot+i));
    m[higher?feather:crown]=c->roundCount+1;
    return ok;
}
#define NODE66(st,fn) SOUL_NODE(State::st,&pets_a::on_stage<fn>,false,false,SoulScope::STAGE,true)
SOUL_PROGRAM(2369,{NODE66(OPERATION_ENTER_EXIT_STAGE,kenEnter),NODE66(BATTLE_ROUND_START,kenStart),
    NODE66(BATTLE_FIRST_MOVE_RIGHT,kenOrder),NODE66(BATTLE_ROUND_END,kenEnd)})
SOUL_PROGRAM(2109,{NODE66(BATTLE_ROUND_START,moonOrder),NODE66(BATTLE_FIRST_ON_SKILL_HIT,moonHit),
    NODE66(BATTLE_SECOND_ON_SKILL_HIT,moonHit)})
SOUL_PROGRAM(2096,{NODE66(OPERATION_ENTER_EXIT_STAGE,horseEnter),NODE66(BATTLE_ROUND_START,horseStart),
    NODE66(BATTLE_FIRST_MOVE_RIGHT,horseOrder),NODE66(BATTLE_FIRST_BEFORE_SKILL_HIT,horseUse),
    NODE66(BATTLE_SECOND_BEFORE_SKILL_HIT,horseUse),NODE66(BATTLE_DEFEAT_STATUS,horseEnd)})
#undef NODE66
}
