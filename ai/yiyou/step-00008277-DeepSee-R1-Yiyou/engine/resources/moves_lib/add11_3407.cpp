// effect_info 2478–2487. Selection uses tools/db_patches/add11_selection.sql.
#include "common.h"
#include "../add11_shared.h"
namespace {
using namespace add11;
EffectResult priority(BattleContext* c,const EffectArgs& a){
    int t=a.int_args[1];
    if(100LL*c->getPet(t).hp<a.int_args[2]*cap(c->getPet(t))) c->ws.priority_nullified[t]=true;
    return EffectResult::kOk;
}
template<int id> EffectResult move(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],t=1-s;
    auto& p=c->getPet(s);auto& q=c->getPet(t);
    auto arg=[&](int i){return a.int_args[i+2];};
    auto count=[&](){
        int n=0;
        for(int i=0;i<=kOfficialAbnormalStatusMaxId;++i)n+=g_core->has_active_anomaly(c,t,i);
        return n;
    };
    if constexpr(id==2478){
        if(p.hp<q.hp)g_core->apply_anomaly_checked(c,t,arg(1),random_anomaly_duration(),s,arg(0),ChanceSource::Skill);
    }else if constexpr(id==2479){
        register_round_effect(c,State::BATTLE_FIRST_MOVE_RIGHT,s,id,arg(0),{s,t,arg(1)},priority);
    }else if constexpr(id==2480){
        if(!count())g_core->pp_restore(c,s,arg(0),false);
    }else if constexpr(id==2481){
        local(p,2481)=1;
    }else if constexpr(id==2482){
        //
        // 本时点结束才派发消强事件，在下一时点红伤落地前执行一次。
        const State st=c->is_second_mover(s)?State::BATTLE_SECOND_ATTACK_DAMAGE
                                            :State::BATTLE_FIRST_ATTACK_DAMAGE;
        register_round_effect(c,st,s,id,1,{s,t,arg(0),arg(1)},[](BattleContext* b,const EffectArgs& args){
            const int side=args.int_args[0];
            int n=g_core->dispel_active_anomalies(b,side);
            if(n)g_core->heal_amount(b,side,cap(b->getPet(side))*(n/args.int_args[2])*args.int_args[3]/100);
            return EffectResult::kOk;
        });
    }else if constexpr(id==2483){
        int amount=cap(q)*(count()/arg(0))*arg(1)/100;
        if(amount)g_core->deal_pink_damage(c,t,amount,DamageKind::PERCENT_VALUE,s);
    }else if constexpr(id==2484){
        c->ws.preemptive_level[s]+=count();
    }else if constexpr(id==2485){
        if(q.shield_bank_.total() && q.hood_bank_.total()){
            g_core->consume_shield(c,t,q.shield_bank_.total(),nullptr);
            q.hood_bank_.clear();
            if(!q.shield_bank_.total())for(int i:{0,1})g_core->apply_anomaly(c,t,arg(i),random_anomaly_duration(),s);
        }
    }else if constexpr(id==2486){
        effect_set_damage_amp_extra(c,EffectArgs(std::vector<int>{s,t,count()/arg(0)*arg(1)}));
    }else if constexpr(id==2487){
        local(p,2487)=c->roundCount+1;
    }
    return EffectResult::kOk;
}
EffectResult m2478(BattleContext* c,const EffectArgs& a){return move<2478>(c,a);}
SKILL_EFFECT(2478,m2478);
EffectResult m2479(BattleContext* c,const EffectArgs& a){return move<2479>(c,a);}
SKILL_EFFECT(2479,m2479);
EffectResult m2480(BattleContext* c,const EffectArgs& a){return move<2480>(c,a);}
SKILL_EFFECT(2480,m2480);
EffectResult m2481(BattleContext* c,const EffectArgs& a){return move<2481>(c,a);}
SKILL_EFFECT(2481,m2481);
EffectResult m2482(BattleContext* c,const EffectArgs& a){return move<2482>(c,a);}
SKILL_EFFECT(2482,m2482);
EffectResult m2483(BattleContext* c,const EffectArgs& a){return move<2483>(c,a);}
SKILL_EFFECT(2483,m2483);
EffectResult m2484(BattleContext* c,const EffectArgs& a){return move<2484>(c,a);}
SKILL_EFFECT(2484,m2484);
EffectResult m2485(BattleContext* c,const EffectArgs& a){return move<2485>(c,a);}
SKILL_EFFECT(2485,m2485);
EffectResult m2486(BattleContext* c,const EffectArgs& a){return move<2486>(c,a);}
SKILL_EFFECT(2486,m2486);
EffectResult m2487(BattleContext* c,const EffectArgs& a){return move<2487>(c,a);}
SKILL_EFFECT(2487,m2487);
}
