// effectIcon 1950 伙伴行，effectDes 498/499，https://wiki.biligame.com/seer/尤莉米特
// 队友出战只登记历史，群芳结算和增幅仅在宿主在场时启用。
namespace flowers {
struct History {
    unsigned seen=0, awarded=0;
    int recorded=0, pending=-1;
};
History& history(ElfPet& p){
    auto& x=p.soulmark_storage[1950];
    if(!x.has_value()) x=History{};
    return std::any_cast<History&>(x);
}
struct Visit { int red=0,pink=0,skill_round=-1,skill_loss=0; };
Visit& visit(ElfPet& p){
    auto& x=p.on_stage_storage[1950];
    if(!x.has_value()) x=Visit{};
    return std::any_cast<Visit&>(x);
}
constexpr auto label="群芳加护";
EffectResult remember(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner,h=a.host_slot;
    auto& pet=c->seerRobot[s].elfPets[h];
    if(pet.soulmark_storage.contains(1950001)) return EffectResult::kOk;
    pet.soulmark_storage[1950001]=true;
    if(c->on_stage[s]!=h) history(pet).seen|=1u<<c->on_stage[s];
    c->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,s,c->roundCount,0,false,
        [s,h](BattleContext* b,const BattleEvent& e){
            if(e.actor!=s || b->on_stage[s]==h) return;
            auto& p=b->seerRobot[s].elfPets[h];
            if(p.hp>0) history(p).seen|=1u<<b->on_stage[s];
        },WatcherScope::TEAM);
    return EffectResult::kOk;
}
EffectResult priority_off(BattleContext* c,const EffectArgs& a){
    c->ws.priority_nullified[a.int_args[0]]=true;
    return EffectResult::kOk;
}
void consume(BattleContext* c,int s){
    auto& p=c->getPet(s);
    remove_mark(p,kAuraMarkName);
    history(p).pending=c->roundCount;
    int t=1-s,start=c->roundCount+1;
    c->rule_center_.grant_switch_lock(s,1950,t,1,start,EffectScope::ON_STAGE,c->round_effect_valid_id[t]);
    auto st=State::BATTLE_FIRST_MOVE_RIGHT;
    Effect e(1950,0,t,1,EffectArgs(std::vector<int>{t}),priority_off);
    auto ce=std::make_unique<ContinuousEffect>(e,st,t,1,start);
    ce->source_id_=1950;
    c->register_skill_effect(st,t,std::move(ce));
}
// 使用事件发生于命中判定之前，技能结束后的追伤在行动结束时单独排队。
EffectResult after_skill(BattleContext* b,const EffectArgs& args){
    int s=args.int_args[0];
    if(b->on_stage[s]!=args.int_args[1] || !onstage_has_soul_mark(b,s,1950)) return EffectResult::kOk;
    auto& p=b->getPet(s);
    if(p.hp<=0) return EffectResult::kOk;
    int drain=args.int_args[2];
    if(drain>0){
        int amount=drain_fixed(b,s,1-s,drain);
        write_int(b,k1950Base+s*kOwnerStride+k1950DrainAudit,amount);
        return EffectResult::kOk;
    }
    int limit=get_mark_count(p,label);
    if(limit<=0 || b->getPet(1-s).hp<=0) return EffectResult::kOk;
    const int own=p.hp, foe=b->getPet(1-s).hp;
    g_core->deal_pink_damage(b,s,1,DamageKind::FIXED,s);
    g_core->deal_pink_damage(b,1-s,1,DamageKind::FIXED,s);
    auto& v=visit(p);
    if(foe==b->getPet(1-s).hp && v.red<limit) ++v.red;
    if(own==p.hp && v.pink<limit) ++v.pink;
    return EffectResult::kOk;
}
void queue(BattleContext* c,int s,int actor,int drain) {
    auto st=c->is_second_mover(actor)?State::BATTLE_SECOND_ACTION_END:State::BATTLE_FIRST_ACTION_END;
    Effect e(1950,0,actor,0,EffectArgs(std::vector<int>{s,c->on_stage[s],drain}),after_skill);
    auto ce=std::make_unique<ContinuousEffect>(e,st,actor,1,c->roundCount);
    ce->once_=true;
    c->register_soulmark_effect(st,actor,std::move(ce));
}
void award(BattleContext* c,int s){
    auto& p=c->getPet(s);
    auto& x=history(p);
    const auto& row=p.soulMark.args.owned_int_args;
    for(int i=0;i<6;++i)
        if((x.seen & ~x.awarded) & (1u<<i)) add_mark_stacks(p,label,row.at(2));
    x.awarded=x.seen;
    if(!p.on_stage_storage.emplace(1950001,true).second) return;
    // 498 按实际掉血累加。技能附伤在技能效果时点，红伤在攻击伤害时点；
    // 排除群芳自身的追伤、状态扣血和其它回合末伤害。
    c->event_center_.register_watcher(EventType::EVENT_TAKE_DAMAGE,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.actor!=1-s || e.target!=s || e.amount<=0) return;
            const auto when=static_cast<State>(e.state);
            if(when!=State::BATTLE_FIRST_SKILL_EFFECT && when!=State::BATTLE_SECOND_SKILL_EFFECT &&
               when!=State::BATTLE_FIRST_ATTACK_DAMAGE && when!=State::BATTLE_SECOND_ATTACK_DAMAGE &&
               when!=State::BATTLE_FIRST_ON_SKILL_HIT && when!=State::BATTLE_SECOND_ON_SKILL_HIT) return;
            auto& v=visit(b->getPet(s));
            if(v.skill_round!=b->roundCount){
                v.skill_round=b->roundCount;
                v.skill_loss=0;
            }
            v.skill_loss+=e.amount;
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],1950);
    c->register_damage_effect(DamagePhase::AMP,s,DamageEffectCategory::AMP,
        [](BattleContext* b,int side){
            auto& d=b->resolvedDamage;
            if(d.attackerId==side && d.isRed && !d.skip_routine_block)
                { const int pct=20*visit(b->getPet(side)).red; d.addPct+=pct; d.final=d.final*(100+pct)/100; }
        });
    c->register_pink_damage_effect(PinkDamagePhase::AMP,s,[](BattleContext* b,int side){
        auto& d=b->resolvedPink;
        if(d.actor==side && d.target!=side) d.final=d.final*(100+20*visit(b->getPet(side)).pink)/100;
    });
    if(row.at(0)<=100) return; // 伙伴行独有
    c->event_center_.register_watcher(EventType::EVENT_SKILL_USED,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(get_mark_count(b->getPet(s),label)>0) queue(b,s,e.actor,0);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],1950);
}
EffectResult settle(BattleContext* c,const SoulNodeArgs& a){
    auto& p=c->getPet(a.owner);
    auto& x=history(p);
    if(x.pending==c->roundCount){
        const auto& v=visit(p);
        x.recorded=v.skill_round==c->roundCount?v.skill_loss:0;
    }
    return EffectResult::kOk;
}
EffectResult defeat(BattleContext* c,const SoulNodeArgs& a){
    int s=a.owner;
    auto& p=c->getPet(s);
    int n=get_mark_count(p,label);
    if(p.hp>0 || n<=0) return EffectResult::kOk;
    settle(c,a); // 先手击败可能直接进入死亡时点，补记本回合的实扣
    remove_mark(p,label);
    for(int i=0;i<6;++i){
        auto& other=c->seerRobot[s].elfPets[i];
        if(i==c->on_stage[s] || other.id<=0 || c->is_vanished(s,i)) continue;
        for(auto& k:other.skills) if(k.pp>=0) k.pp=std::min(k.maxPP,k.pp+n);
    }
    const int amount=history(p).recorded*20*n/100;
    if(amount<=0) return EffectResult::kOk;
    // EventCenter 复制回调再执行，闭包内布尔值无法消费。仅在己方事件命中后移除。
    auto entry=std::make_shared<int>();
    *entry=c->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,s,c->roundCount,0,false,
        [s,amount,entry](BattleContext* b,const BattleEvent& e) {
            if(e.actor!=s) return;
            b->event_center_.remove_watcher(*entry);
            auto first=std::make_shared<int>();
            *first=b->event_center_.register_watcher(EventType::EVENT_SKILL_USED,s,b->roundCount,0,false,
                [s,amount,first](BattleContext* ctx,const BattleEvent& ev) {
                    if(ev.actor!=s) return;
                    ctx->event_center_.remove_watcher(*first);
                    g_core->deal_pink_damage(ctx,1-s,amount,DamageKind::PERCENT_VALUE,s);
                },WatcherScope::ON_STAGE,b->watcher_valid_id[s],1950);
        },WatcherScope::TEAM);
    return EffectResult::kOk;
}
} // namespace flowers
