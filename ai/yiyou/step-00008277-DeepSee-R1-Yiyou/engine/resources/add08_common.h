#pragma once
// DES 471 随精灵，472 绑定对方，层数显示在当前出战者面板。
namespace add08 {
inline int arg(BattleContext* c,int s,int index){return c->getPet(s).soulMark.args.owned_int_args.at(index);}
inline int count(const ElfPet& p,int id){
    for(auto& m:p.marks)if(m.id==id)return m.count;
    return 0;
}
inline void change(ElfPet& p,int id,int delta){
    int n=std::clamp(count(p,id)+delta,0,id==471?3:200);
    std::erase_if(p.marks,[=](const Mark& m){return m.id==id;});
    if(n)p.marks.emplace_back(id,id==471?"寂杀之魄":"肃霜之禁",n);
}
// 两个来源共用一份队伍监听及伤害上限。切换时只移动剩余值，不能在退场者留副本。
inline void grantFrost(BattleContext* c,int side,int amount){
    if(amount<=0)return;
    change(c->getPet(side),472,amount);
    const int key=4720800+side;
    if(c->plugin_storage.contains(key))return;
    c->plugin_storage[key]=1;
    c->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,side,c->roundCount,0,false,
        [side](BattleContext* b,const BattleEvent& e){
            if(e.actor!=side)return;
            int slot=b->prev_on_stage_slot[side];
            if(slot<0||slot==b->on_stage[side])return;
            auto& prev=b->seerRobot[side].elfPets[slot];
            int left=count(prev,472);
            if(!left)return;
            change(prev,472,-left);
            if(e.switch_cause==int(SwitchCause::DEATH))return;
            if(e.switch_cause==int(SwitchCause::ACTIVE))left-=200-50*count(b->getPet(1-side),471);
            if(left>0)change(b->getPet(side),472,left);
        },WatcherScope::TEAM,0,472);
    c->event_center_.register_watcher(EventType::EVENT_DEATH,side,c->roundCount,0,false,
        [side](BattleContext* b,const BattleEvent& e){
            if(e.target==side&&e.slot>=0)change(b->seerRobot[side].elfPets[e.slot],472,-200);
        },WatcherScope::TEAM,0,472);
    c->register_damage_effect(DamagePhase::CAP,1-side,DamageEffectCategory::MITIGATE,
        [](BattleContext* b,int self){
            auto& d=b->resolvedDamage;
            if(d.defenderId!=self||d.attackerId!=1-self||!d.isRed||b->ws.attack_credential[1-self].ignore_damage_limit)return;
            auto& p=b->getPet(1-self);
            int n=count(p,472);
            if(n>0&&d.final>n){d.final=n;change(p,472,-200+50*count(b->getPet(self),471));}
        },EffectScope::TEAM);
}
inline bool stat(BattleContext* c,int s,int sign){
    for(int i=0;i<6;++i)if(c->ability_levels[s][i]*sign>0)return true;
    return false;
}
inline bool abnormal(BattleContext* c,int s){
    for(int i=0;i<=kOfficialAbnormalStatusMaxId;++i)if(g_core->has_active_anomaly(c,s,i))return true;
    return false;
}
inline bool landed(ApplyAnomalyResult r){
    return r==ApplyAnomalyResult::SUCCESS||r==ApplyAnomalyResult::REPLACED_EXISTING||
           r==ApplyAnomalyResult::DURATION_EXTENDED;
}
inline void watch(BattleContext* c,int s,int id,EventType t,auto fn,int rounds=0){
    c->event_center_.register_watcher(t,s,c->roundCount,rounds,false,fn,
        WatcherScope::ON_STAGE,c->watcher_valid_id[s],id);
}
// 双方选择桶结束再判最终先制。只在当前回合的第二侧被动桶执行一次。
inline void latePriority(BattleContext* c,int s,int id,EffectFn fn){
    auto st=State::BATTLE_FIRST_MOVE_RIGHT;
    Effect e(id,0,1,1,EffectArgs(std::vector<int>{s}),fn);
    auto ce=std::make_unique<ContinuousEffect>(e,st,1,1,c->roundCount);
    ce->scope_=EffectScope::TEAM;
    c->passive_effects.register_effect(st,1,std::move(ce),c->round_effect_valid_id[1]);
}
}
