// effect_icon 2041 + effect_des 185/370，场景 11800
#include "common.h"
#include "../add18_star.h"
namespace {
using namespace star18;
EffectResult enterStar(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a), slot=c->on_stage[s];
    auto& p=c->getPet(s);
    p.soulmark_storage[first]=1;
    shield(c,s,read(p,layers));
    auto watch=[&](EventType t,auto fn){
        c->event_center_.register_watcher(t,s,c->roundCount,0,false,fn,WatcherScope::ON_STAGE,c->watcher_valid_id[s],2041);
    };
    watch(EventType::EVENT_SKILL_USED,[s](BattleContext* b,const BattleEvent& e){
        auto& h=b->getPet(s);
        if(e.actor==s){
            if(read(h,snapshot)==3)for(int i=0;i<4;++i)g_core->pp_restore_points(b,s,i,1);
        }else if(e.actor==1-s && read(h,first)){
            h.soulmark_storage.erase(first);
            if(analyze(b,s,b->executing_skill_slot(1-s)))shield(b,s,read(h,layers)+1);
        }
    });
    watch(EventType::EVENT_ANOMALY_IMMUNED,[s](BattleContext* b,const BattleEvent& e){
        int n=read(b->getPet(s),layers);
        if(e.target!=s||!n)return;
        b->getPet(s).soulmark_storage[layers]=n-1;
        if(n==1){g_core->break_round_effects(b,1-s);g_core->clear_stat_boosts(b,1-s);}
    });
    // 下场时监听随在场版本清理，故解放使用队伍监听，按被替换者槽位判定。
    if(!read(p,4450186)){
        p.soulmark_storage[4450186]=1;
        c->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,s,c->roundCount,0,false,
        [s,slot](BattleContext* b,const BattleEvent& e){
            if(e.actor!=s||b->on_stage[s]==slot)return;
            auto& old=b->seerRobot[s].elfPets[slot];
            auto* sk=release(b,s,old);
            if(!sk)return;
            bool attr=sk->type==SkillType::Attribute;
            if(old.hp<=0){
                if(attr)for(int k=0;k<5;++k)g_core->pp_restore_slot(b,s,b->on_stage[s],k);
                else g_core->reset_hp(b,s,100);
            }else if(attr){
                for(auto& x:old.skills)if(x.pp>=0&&x.pp<x.maxPP)++x.pp;
            }else{
                int cap=resolve_pet_max_hp(old);
                old.hp=std::min(cap,old.hp+cap/3);
            }
        },WatcherScope::TEAM,0,2041);
    }
    return EffectResult::kOk;
}
// 被动桶晚于技能先制桶，避免先制基值在封顶之后才加上。
EffectResult capStar(BattleContext* c,const EffectArgs& a){
    int& v=c->ws.preemptive_level[a.int_args[0]];
    v=std::min(3,v);
    return EffectResult::kOk;
}
EffectResult starStart(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a),t=1-s;
    auto& h=c->getPet(s);
    auto& w=c->ws;
    int n=grade(c,s);
    h.soulmark_storage[snapshot]=n;
    h.soulmark_storage[speed]=int(w.getTempAbilityValue(s,NumericalPropertyIndex::SPEED)>w.getTempAbilityValue(t,NumericalPropertyIndex::SPEED));
    h.soulmark_storage[hp]=int(h.hp>c->getPet(t).hp);
    if(n){w.view_levels[t][4]=std::min(0,w.view_levels[t][4]);w.force_involve[s]=true;}
    if(n>=2){w.ignore_shield[s]=true;w.skill_pp_cost_multiplier[s]=0;}
    if(n==3){
        auto when=State::BATTLE_FIRST_MOVE_RIGHT;
        Effect e(2041,0,t,0,EffectArgs(std::vector<int>{t}),&capStar);
        auto ce=std::make_unique<ContinuousEffect>(e,when,t,1,c->roundCount);
        ce->source_id_=2041;
        ce->once_=true;
        c->passive_effects.register_effect(when,t,std::move(ce),c->round_effect_valid_id[t]);
    }
    return EffectResult::kOk;
}
EffectResult starMove(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);
    if(c->roundChoice[s][0]==1)c->ws.preemptive_level[s]+=read(c->getPet(s),speed);
    return EffectResult::kOk;
}
EffectResult starEnd(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);
    if(read(c->getPet(s),hp))for(int i=0;i<6;++i)g_core->stat_change(c,s,i,1);
    return EffectResult::kOk;
}
}
SOUL_PROGRAM(2041,{SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,&enterStar,false,false,SoulScope::STAGE,true),
 SoulMarkNodeRef(State::BATTLE_ROUND_START,&starStart,false,false,SoulScope::STAGE,true),
 SoulMarkNodeRef(State::BATTLE_FIRST_MOVE_RIGHT,&starMove,false,false,SoulScope::STAGE,true),
 SoulMarkNodeRef(State::BATTLE_ROUND_END,&starEnd,false,false,SoulScope::STAGE,true)})
STATE_DISPLAY(4450180,"未来奇点","int")
STATE_DISPLAY(4450181,"解析槽位","int")
