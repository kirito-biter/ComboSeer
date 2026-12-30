// effect_icon 1944、2476；effect_des 459–462。后台按槽位跟踪攻击，见 11501。
#include "common.h"
#include "../xuan_public_pp.h"
namespace {
constexpr int layers=459,arc=462,window=194401,lost=194402,guard=247601,armed=194403;
void reset(ElfPet& p){
    remove_mark(p.marks,layers);
    int n=any_int_or(p.soulmark_storage[1797]);
    if(n)add_mark(p.marks,layers,"堕恶神祇",n);
}
EffectResult afterAttack(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],slot=a.int_args[1],f=1-s;
    auto& p=c->seerRobot[s].elfPets[slot];
    auto& foe=c->getPet(f);
    if(c->on_stage[s]==slot||p.hp<=0||foe.hp<=0)return EffectResult::kOk;
    int n=get_mark_count(p,"堕恶神祇");
    add_mark(p.marks,layers,"堕恶神祇",std::min(n+1,3));
    int amount=p.numericalProperties[NumericalPropertyIndex::SPECIAL_ATTACK]/5;
    int used=c->executing_skill_slot(f);
    if(p.soulMark.id==1944){
        if(foe.hp*5<resolve_pet_max_hp(foe)){
            if(used>=0){
                g_core->pp_zero_slot(c,f,used,s);
                xuan_public_pp::cleared(foe,used);
            }
        }else g_core->deal_true_damage(c,f,amount,s);
    }else{
        if(foe.hp<=amount)g_core->deal_true_damage(c,f,amount,s);
        else add_mark(foe.marks,arc,"虚饰弧光",amount+get_mark_count(foe,"虚饰弧光"));
        std::vector<int> empty;
        for(int i=0;i<5;i++)if(c->getPet(s).skills[i].id>0&&c->getPet(s).skills[i].pp==0)empty.push_back(i);
        if(!empty.empty()&&used>=0&&foe.skills[used].pp>0){
            int before=foe.skills[used].pp;
            g_core->pp_zero_slot(c,f,used,s);
            xuan_public_pp::cleared(foe,used);
            int share=(before-foe.skills[used].pp)/int(empty.size());
            for(int i:empty)g_core->pp_restore_points(c,s,i,share);
        }
    }
    return EffectResult::kOk;
}
EffectResult observe(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner,slot=a.host_slot;
    auto& host=c->seerRobot[s].elfPets[slot];
    if(!host.soulmark_storage.emplace(194400,true).second)return EffectResult::kOk;
    for(auto t:{EventType::EVENT_SKILL_USED,EventType::EVENT_TAKE_DAMAGE,
                EventType::EVENT_ENTER_STAGE,EventType::EVENT_SKILL_ARMOR_RESOLVED}){
        c->event_center_.register_watcher(t,s,c->roundCount,0,false,
          [s,slot](BattleContext* b,const BattleEvent& e){
            auto& p=b->seerRobot[s].elfPets[slot];
            auto& foe=b->getPet(1-s);
            auto& mem=p.soulmark_storage;
            if(e.type==EventType::EVENT_ENTER_STAGE&&e.actor==s&&b->prev_on_stage_slot[s]==slot){
                if(p.soulMark.id==1944){
                    if(any_int_or(mem[armed]))mem[lost]=1;
                    if(!p.shield_bank_.quantity_of(layers)&&!p.hood_bank_.quantity_of(layers))reset(p);
                }
                p.shield_bank_.refresh_source(layers,0);p.hood_bank_.refresh_source(layers,0);
                mem[window]=-1;
            }
            if(e.type==EventType::EVENT_SKILL_USED&&e.actor==1-s&&!e.used_attribute&&b->on_stage[s]!=slot&&p.hp>0){
                auto st=b->is_second_mover(e.actor)?State::BATTLE_SECOND_ACTION_END:State::BATTLE_FIRST_ACTION_END;
                Effect fx(p.soulMark.id,0,e.actor,0,EffectArgs(std::vector<int>{s,slot}),afterAttack);
                auto ce=std::make_unique<ContinuousEffect>(fx,st,e.actor,1,b->roundCount);
                ce->once_=true;
                b->register_soulmark_effect(st,e.actor,std::move(ce));
            }
            if(e.type==EventType::EVENT_SKILL_ARMOR_RESOLVED&&e.actor==s&&e.amount==2476
                &&e.blocked&&any_int_or(mem[guard],-1)==b->roundCount){
                // 对方的虚饰弧光包含已切下的对象。当前进攻被免疫才结算。
                for(auto& enemy:b->seerRobot[1-s].elfPets)remove_mark(enemy.marks,arc);
                if(b->on_stage[s]!=slot)reset(p);
            }
            if(e.type!=EventType::EVENT_TAKE_DAMAGE||e.target!=1-s||e.actor!=s||e.amount<=0)return;
            auto st=static_cast<State>(e.state);
            if(st!=State::BATTLE_FIRST_ATTACK_DAMAGE&&st!=State::BATTLE_SECOND_ATTACK_DAMAGE&&
               st!=State::BATTLE_FIRST_SKILL_EFFECT&&st!=State::BATTLE_SECOND_SKILL_EFFECT)return;
            if(foe.hp>0&&foe.hp<get_mark_count(foe,"虚饰弧光")){
                remove_mark(foe.marks,arc);g_core->force_hp_to_zero(b,1-s,s);
            }
          },WatcherScope::TEAM,0,host.soulMark.id,BattleCallbackCopy::Audited);
    }
    return EffectResult::kOk;
}
EffectResult enter(BattleContext* c,const SoulNodeArgs& a){
    auto& p=c->getPet(a.owner);
    int n=get_mark_count(p,"堕恶神祇");
    for(auto bank:{&p.shield_bank_,&p.hood_bank_}){
        bank->refresh_source(layers,n*100);
        if(n&&!bank->quantity_of(layers))bank->add(ShieldBank::kSoulShieldPriority,n*100,layers,0);
    }
    if(n==3&&!any_int_or(p.soulmark_storage[lost])){
        p.soulmark_storage[window]=c->roundCount+1;
        p.soulmark_storage[armed]=1;
    }
    return EffectResult::kOk;
}
EffectResult phase(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner;
    auto& p=c->seerRobot[s].elfPets[a.host_slot];
    auto& mem=p.soulmark_storage;
    bool start=c->currentState==State::BATTLE_ROUND_START;
    if(start&&any_int_or(mem[guard],-1)==c->roundCount)
        c->grant_skill_invalid(s,1-s,a.host_slot,2476,SealKind::SEAL_ATTACK,0,1,true,EffectScope::TEAM);
    if(c->on_stage[s]!=a.host_slot||p.hp<=0)return EffectResult::kOk;
    bool both=p.shield_bank_.quantity_of(layers)>0&&p.hood_bank_.quantity_of(layers)>0;
    if(start){
        auto& rules=c->anomaly_conversion[s];
        if(both){
            for(int i=0;i<=kOfficialAbnormalStatusMaxId;i++)if(i!=16)rules[i]=16;
        }else std::erase_if(rules,[](const auto& kv){return kv.second==16;});
    }
    if(!both&&any_int_or(mem[window],-1)>=c->roundCount){
        if(p.soulMark.id==1944)
            g_core->seal_skill(c,s,1-s,1944,false,true,1,0,false,-1,EffectScope::ON_STAGE,false,100,false);
        else if(!start)mem[guard]=c->roundCount+1;
    }
    return EffectResult::kOk;
}
}
#define ADD15_LOKI(id) SOUL_PROGRAM(id,{ \
    SOUL_NODE(State::OPERATION_ENTER_EXIT_STAGE,&observe,false,true,SoulScope::ROSTER,true), \
    SOUL_NODE(State::OPERATION_ENTER_EXIT_STAGE,&enter,false,false,SoulScope::STAGE,true), \
    SOUL_NODE(State::BATTLE_ROUND_START,&phase,false,false,SoulScope::ROSTER,true), \
    SOUL_NODE(State::BATTLE_ROUND_END,&phase,false,false,SoulScope::ROSTER,true)})
ADD15_LOKI(1944);
ADD15_LOKI(2476);
