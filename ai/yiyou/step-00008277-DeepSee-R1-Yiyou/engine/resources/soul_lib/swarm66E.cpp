// effect_icon 2216、1964、1970、2576，DES 251。见场景 15400/15401。
#include "pets_a_stage.h"
#include "../round_end_116A.h"
#include "../absorb.h"
#include "../swarm66E_field.h"
namespace {
using Node=const SoulNodeArgs&;
constexpr auto ok=EffectResult::kOk;
constexpr int eye=221601;
void observe(BattleContext* c,int s){
    auto& p=c->getPet(s);
    auto& q=c->getPet(1-s);
    if(p.hp<=0||q.hp<=0)return;
    const auto& v=p.soulMark.args.owned_int_args;
    if(!has_mark(q.marks,eye)){
        add_mark(q.marks,eye,"窥目");
        absorb_hp::take(c,s,1-s,v.at(0),DamageKind::FIXED);
        return;
    }
    remove_mark(q.marks,eye);
    if(c->has_any_active_abnormal_status(1-s)){
        // DES 310：转化不触发施加、受控或抗性，时长未指定时按正常异常的 2–3 轮。
        int cap=c->anomaly_duration_cap[1-s];
        int rounds=cap>0&&cap<=2?cap:choose_soul_range(*c,2216,0,s,1-s,2,3);
        g_core->dispel_active_anomalies(c,1-s);
        g_core->set_abnormal_status_end_round(c,1-s,int(AbnormalStatusId::Curse),c->roundCount+rounds);
    }else g_core->apply_anomaly_checked(c,1-s,int(AbnormalStatusId::Fear),
                                        random_anomaly_duration(),s,v.at(1),ChanceSource::SoulMark);
}
EffectResult restore_type(BattleContext* c,const EffectArgs& a){
    auto v=a.int_args;
    if(c->on_stage[v[0]]==v[1]){
        auto& el=c->ws.view_elementalAttributes[v[0]];
        el[0]=v[2];el[1]=v[3];
    }
    return ok;
}
EffectResult watch_dragon(BattleContext* c,Node a){
    const int s=a.owner,t=1-s;
    c->event_center_.register_watcher(EventType::EVENT_SKILL_USED,s,c->roundCount,0,false,
        [s,t](BattleContext* b,const BattleEvent& e){
            if(e.actor!=t)return;
            auto& el=b->ws.view_elementalAttributes[t];
            if(el[0]!=15&&el[1]!=15&&!has_mark(b->getPet(t).marks,eye))return;
            if(e.used_attribute){
                b->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),0,1,0,true,EffectScope::ON_STAGE,0,2216);
                return;
            }
            // 与 2098 挫折预言一致，只在本次攻击内撤销本系和克制。
            auto st=b->is_second_mover(t)?State::BATTLE_SECOND_ACTION_END:State::BATTLE_FIRST_ACTION_END;
            Effect fx(2216,0,t,0,EffectArgs(std::vector<int>{t,b->on_stage[t],el[0],el[1]}),restore_type);
            auto ce=std::make_unique<ContinuousEffect>(fx,st,t,1,b->roundCount);
            ce->once_=true;
            b->register_soulmark_effect(st,t,std::move(ce));
            b->ws.restraint_view[t]=1;
            b->ws.force_involve[t]=false;
            el[0]=el[1]=0;
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2216,BattleCallbackCopy::Audited);
    c->event_center_.register_watcher(EventType::EVENT_ATTACK_RESOLVED,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){if(e.target==s&&e.actor==1-s)observe(b,s);},
        WatcherScope::ON_STAGE,c->watcher_valid_id[s],2216,BattleCallbackCopy::Audited);
    return ok;
}
EffectResult used(BattleContext* c,Node a){
    int s=a.owner;
    if(c->skill_use_seq[s]>c->ws.skill_use_seq_round_start[s]&&
       c->ws.skill_type_view[s]!=int(SkillType::Attribute))observe(c,s);
    return ok;
}
using namespace dido66;
STATE_DISPLAY(196403,"次元之琴场地截止轮","int")
STATE_DISPLAY(196404,"下轮场地","int")
STATE_DISPLAY(196405,"下轮场地时长","int")
EffectResult concert(BattleContext* c,Node a){
    auto& p=c->getPet(a.owner);
    if(!has_mark(p.marks,pool)&&!has_mark(p.marks,stage))
        set(p,c->roundCount%2?stage:pool,c->roundCount+5);
    return ok;
}
void leave(BattleContext* c,int s){clear(c->getPet(s));}
EffectResult prepare(BattleContext* c,Node a){
    auto& p=c->getPet(a.owner);
    auto& m=p.on_stage_storage;
    if(m.contains(next)){
        set(p,any_int_or(m.at(next)),c->roundCount+any_int_or(m.at(duration)));
        m.erase(next);m.erase(duration);
    }
    if(has_mark(p.marks,pool))c->ws.must_hit_grant[a.owner]=true;
    if(has_mark(p.marks,stage))c->ws.damage_add_pct[a.owner]+=130;
    return ok;
}
EffectResult finish(BattleContext* c,Node a){
    auto& p=c->getPet(a.owner);
    if(p.hp<=0)return ok;
    if(has_mark(p.marks,pool))g_core->heal_amount(c,a.owner,300);
    if(has_mark(p.marks,stage))g_core->pp_restore(c,a.owner,1,false);
    return ok;
}
EffectResult expire(BattleContext* c,Node a){
    auto& p=c->getPet(a.owner);
    auto it=p.on_stage_storage.find(expiry);
    if(it!=p.on_stage_storage.end()&&c->roundCount+1>=any_int_or(it->second))clear(p);
    return ok;
}
EffectResult insect_start(BattleContext* c,Node a){
    int s=a.owner;
    const auto& v=c->getPet(s).soulMark.args.owned_int_args;
    if(c->has_any_active_abnormal_status(1-s))c->ws.preemptive_level[s]+=v.at(0);
    else g_core->pp_reduce(c,1-s,v.at(1));
    return ok;
}
EffectResult settle_insect(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    if(c->on_stage[s]!=a.int_args[1] || c->getPet(s).soulMark.id!=1970)return ok;
    auto& p=c->getPet(s);
    int empty=0;
    for(const auto& k:p.skills)empty+=k.id>0&&k.pp==0;
    if(!empty||p.hp<=0)return ok;
    const auto& v=p.soulMark.args.owned_int_args;
    int amount=resolve_pet_max_hp(p)/v.at(2);
    g_core->pp_restore(c,s,v.at(5),false);
    g_core->heal_amount(c,s,amount);
    g_core->deal_pink_damage(c,1-s,amount,DamageKind::PERCENT_VALUE,s);
    if(empty>=v.at(3)&&c->getPet(1-s).hp>0){
        g_core->break_round_effects(c,1-s);
        g_core->apply_anomaly_checked(c,1-s,int(AbnormalStatusId::Silence),random_anomaly_duration(),
                                      s,v.at(4),ChanceSource::SoulMark);
    }
    return ok;
}
EffectResult insect_end(BattleContext* c,Node a){
    before_countdown::enqueue(c,a.owner,1970,settle_insect);
    return ok;
}
EffectResult exchange(BattleContext* c,Node a){
    int s=a.owner,t=1-s;
    auto& p=c->getPet(s);
    auto& q=c->getPet(t);
    if(p.hp<=0||q.hp<=0)return ok;
    // 同 705，交换不走伤害和治疗，比较交换且钳到上限后的体力。
    int old=p.hp;
    p.hp=std::min(q.hp,resolve_pet_max_hp(p));
    q.hp=std::min(old,resolve_pet_max_hp(q));
    if(p.hp>q.hp)
        g_core->apply_anomaly_checked(c,t,int(AbnormalStatusId::Fear),random_anomaly_duration(),s,50,ChanceSource::SoulMark);
    if(p.hp<q.hp)
        c->rule_center_.grant_seal(s,c->on_stage[s],2576,t,SealKind::SEAL_ATTRIBUTE,0,1,true,
            EffectScope::ON_STAGE,nullptr,c->round_effect_valid_id[s],false,c->roundCount);
    return ok;
}
#define E66(st,fn) SOUL_NODE(State::st,&pets_a::on_stage<fn>,false,false,SoulScope::STAGE,true)
SOUL_PROGRAM(2216,{E66(OPERATION_ENTER_EXIT_STAGE,watch_dragon),E66(BATTLE_FIRST_AFTER_ACTION,used),E66(BATTLE_SECOND_AFTER_ACTION,used)})
SOUL_PROGRAM(1964,{E66(OPERATION_ENTER_EXIT_STAGE,concert),E66(BATTLE_ROUND_START,prepare),E66(BATTLE_ROUND_END,finish),E66(BATTLE_ROUND_REDUCTION_NEW_ROUND_END,expire)})
SOUL_MARK_HOOKS(1964,nullptr,leave)
SOUL_PROGRAM(1970,{E66(BATTLE_ROUND_START,insect_start),E66(BATTLE_OLD_ROUND_END_1,insect_end)})
SOUL_PROGRAM(2576,{E66(OPERATION_ENTER_EXIT_STAGE,exchange)})
#undef E66
}
