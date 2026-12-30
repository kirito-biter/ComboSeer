// effect_icon 2447，effect_des 427、428。双龙是额外精灵，按来源查找，不能假定固定槽位。
#pragma once
namespace dragons09 {
constexpr int id=2447;
struct StateData { int shield=0, anomaly=-1, retaliated=-1; };
inline StateData& data(BattleContext* c,int s){
    auto& v=c->getPet(s).on_stage_storage[id];
    if(!v.has_value()) v=StateData{};
    return std::any_cast<StateData&>(v);
}
inline ExtraSpirit* dragon(BattleContext* c,int s,int n){
    for(auto& d:c->extra_spirits[s]) if(d.source_effect_id==id && n--==0) return &d;
    return nullptr;
}
inline bool dead(BattleContext* c,int s,int n){
    auto d=dragon(c,s,n);
    return d && d->state==ExtraSpiritState::DEAD;
}
inline int count(BattleContext* c,int s,bool alive){
    int n=0;
    for(auto& p:c->seerRobot[s].elfPets)
        if(p.id>0 && ((p.hp>0)==alive || p.elementalAttributes[0]==15 || p.elementalAttributes[1]==15)) ++n;
    for(auto& d:c->extra_spirits[s])
        if(d.state==ExtraSpiritState::ALIVE || d.state==ExtraSpiritState::DEAD)
            n+=d.element==15 || (d.state==ExtraSpiritState::ALIVE)==alive;
    return n;
}
inline void sacrifice(BattleContext* c,int s,int n){
    dragon(c,s,n)->state=ExtraSpiritState::DEAD;
    for(auto& skill:c->getPet(s).skills)
        if(skill.id==(n?38147:38148)) skill.register_usability_effect(n?2358:2359,SkillUsabilityEffectType::IgnorePP);
    if(n) g_core->raise_max_hp_pct(c,s,c->on_stage[s],20);
    else c->ws.damage_reduce_mul[s][3]=20;
}
inline void drain(BattleContext* c,int s){
    auto& moves=c->getPet(1-s).skills;
    std::array<int,5> before{};
    for(int i=0;i<5;i++) before[i]=moves[i].pp;
    g_core->pp_reduce(c,1-s,1);
    bool seal=false;
    for(int i=0;i<5;i++) if(before[i]>moves[i].pp){
        g_core->pp_restore_points(c,s,i,1);
        seal|=moves[i].pp==0;
    }
    if(seal)c->grant_skill_invalid(s,1-s,c->on_stage[s],id,SealKind::SEAL_ATTACK,0,1,false,
                                    EffectScope::ON_STAGE,EffectWindowKind::NextRounds);
}
inline EffectResult deploy(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    if(dragon(c,s,0)) return EffectResult::kOk;
    ExtraSpirit d;
    d.element=15; d.source_effect_id=id; d.source_side=s; d.linked_slot=a.int_args[2];
    c->extra_spirits[s].push_back(d);
    c->extra_spirits[s].push_back(d);
    // 一招连续施加多种异常时事件带尚未派发。记录每轮开始时的到期戳，
    // 让同招中后续异常也看到刚落地的臣服或疲惫，下一轮不能沿用旧异常。
    c->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),0,0,2447090,true,
        EffectScope::TEAM,0,id,ImmunityTier::Modern,
        [s](const BattleContext* b,int){
            auto* ctx=const_cast<BattleContext*>(b);
            for(int n:{0,1}){
                int status=n?7:31;
                if(dead(ctx,s,n) && !onstage_has_soul_mark(ctx,s,id))continue;
                auto& state=b->plugin_storage;
                auto it=state.find(2447090+s*2+n);
                int last=it==state.end()?0:std::any_cast<int>(it->second);
                auto end=b->abnormal_status_end_round[s][status];
                if(end>b->roundCount && end>last)return true;
            }
            return false;
        });
    // 230115_02，S4：被免疫、反弹、抵抗的异常也记为尝试，S5 已反击则不重复吸 PP。
    for(auto kind:{EventType::EVENT_ANOMALY_IMMUNED,EventType::EVENT_ANOMALY_RESISTED,
                   EventType::EVENT_ANOMALY_CONVERTED})
        c->event_center_.register_watcher(kind,s,c->roundCount,0,false,
            [s](BattleContext* b,const BattleEvent& e){
                if(e.target==s && onstage_has_soul_mark(b,s,id))data(b,s).anomaly=b->roundCount;
            },WatcherScope::TEAM);
    c->event_center_.register_watcher(EventType::EVENT_ANOMALY_APPLIED,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.target!=s) return;
            bool active=onstage_has_soul_mark(b,s,id);
            if(active)data(b,s).anomaly=b->roundCount;
            if((e.amount==31 && (active || !dead(b,s,0))) || (e.amount==7 && (active || !dead(b,s,1))))
                b->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),0,1,id,false,
                                  dead(b,s,e.amount==7)?EffectScope::ON_STAGE:EffectScope::TEAM,0,2447091);
        },WatcherScope::TEAM);
    g_core->register_death_interceptor(c,DeathInterceptor{id*10+s,s,false,
        [s](BattleContext* b,int side,int slot,int,DefeatCause cause){
            if(side!=s || slot!=b->on_stage[s] || cause!=DefeatCause::DAMAGE ||
               !onstage_has_soul_mark(b,s,id) || dead(b,s,0)) return false;
            auto& hit=b->last_landed_hit[s][slot];
            int amount=hit.kind==int(DamageKind::NORMAL)?b->resolvedDamage.final:hit.amount;
            if(amount<=data(b,s).shield) return false;
            sacrifice(b,s,0);
            b->getPet(s).hp=std::max(1,resolve_pet_max_hp(b->getPet(s))/5);
            return true;
        }});
    return EffectResult::kOk;
}
inline EffectResult enter(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    deploy(c,a);
    auto& st=data(c,s);
    st.shield=count(c,s,true)*100;
    auto& bank=c->getPet(s).shield_bank_;
    if(bank.quantity_of(id))bank.refresh_source(id,st.shield);
    else bank.add(ShieldBank::kSoulShieldPriority,st.shield,id,0);
    c->register_pink_damage_effect(PinkDamagePhase::REDUCE_EXTRA,s,[](BattleContext* b,int side){
        if(b->resolvedPink.target==side && dead(b,side,0)) b->resolvedPink.final=b->resolvedPink.final*4/5;
    });
    c->event_center_.register_watcher(EventType::EVENT_SKILL_USED,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.target!=s || e.actor!=1-s || data(b,s).anomaly==b->roundCount) return;
            // S5 使用级，乱撞等攻击落空仍触发。S4 与 S5 当轮只选一支。
            if(e.used_attribute || data(b,s).retaliated==b->roundCount) return;
            g_core->deal_pink_damage(b,1-s,resolve_pet_max_hp(b->getPet(s))/5,DamageKind::PERCENT_VALUE,s);
            data(b,s).retaliated=b->roundCount;
            drain(b,s);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],id);
    c->event_center_.register_watcher(EventType::EVENT_TAKE_DAMAGE,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            // effect_des 428 只认非致死伤害。先注册的保命监听可能已把 0 血救回。
            if(e.actor!=s || e.target!=1-s || e.amount<=0 || e.lethal_damage || dead(b,s,1)) return;
            int hp=b->getPet(1-s).hp;
            if(hp>0 && hp*5<resolve_pet_max_hp(b->getPet(s))){
                sacrifice(b,s,1);
                g_core->attach_hp_consume_mark(b,s,b->on_stage[s],1-s,b->on_stage[1-s]);
            }
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],id);
    return EffectResult::kOk;
}
inline EffectResult snapshot(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    for(int n:{0,1})c->plugin_storage[2447090+s*2+n]=c->abnormal_status_end_round[s][n?7:31];
    return EffectResult::kOk;
}
inline EffectResult start(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    c->ws.damage_add_pct[s]+=10*count(c,s,false);
    if(dead(c,s,0)) c->ws.damage_reduce_mul[s][3]=20;
    return EffectResult::kOk;
}
inline EffectResult end(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    if(data(c,s).anomaly==c->roundCount && data(c,s).retaliated!=c->roundCount && c->getPet(s).hp>0){
        g_core->heal_amount(c,s,resolve_pet_max_hp(c->getPet(s))/5);
        drain(c,s);
    }
    return EffectResult::kOk;
}
}
