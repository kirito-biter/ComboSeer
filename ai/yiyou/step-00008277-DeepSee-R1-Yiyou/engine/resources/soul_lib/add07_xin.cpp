// effect_icon 1357, effect_des 75, 190, 403. See scenario 10703.
#include "common.h"
#include <primitives/battle_primitives.h>
namespace {
constexpr int blessing=135701, weakened=135702, leadLock=135703;
constexpr int fellRound=135704;
void immunity(BattleContext* c,int s,int turns){
    for(auto k:{ImmunityType::PINK_DAMAGE,ImmunityType::STAT_DROP})
        c->grant_immunity(s,k,coverage_all(),0,turns,0,true,EffectScope::ON_STAGE,0,1357);
    c->add_resist_boost(s,c->on_stage[s],BattleContext::ResistLayer::SoulMark,0,100,100);
}
void expel(BattleContext* c,int side){
    for(int i=0;i<6;++i){
        const auto& p=c->seerRobot[side].elfPets[i];
        if(i!=c->on_stage[side] && p.hp>0 && !p.is_locked){
            c->forced_expel_pending[side]=1;
            return;
        }
    }
}
// effect_des 189、混元天尊 S1：开局先决定实际登场者，不能等选招后才换。
// 辛耗尽走下一轮操作阶段的 expel，和这次开场结算分开。
EffectResult leadExpel(BattleContext* c,const EffectArgs& a){
    const int s=a.int_args[0],t=1-s;
    if(c->is_boss_challenge || c->on_stage[s]!=a.int_args[1] ||
       c->getPet(s).hp<=0 || !roll_soul_percent(*c,1357,0,s,t,50))
        return EffectResult::kOk;
    const int old=c->on_stage[t];
    ChanceOption candidates[6];
    int count=0;
    for(int i=0;i<6;++i){
        const auto& p=c->seerRobot[t].elfPets[i];
        if(i!=old && p.hp>0 && !p.is_locked)candidates[count++]={i,1};
    }
    if(!count)return EffectResult::kOk;
    const int next=soul_chance_core().choose_legacy_slot(c,
        {candidates,static_cast<std::size_t>(count)},
        chance_site(ChanceSiteKind::ForcedExpel,0,0,t,old),ChanceSingleton::ConsumeDraw);
    // 初始登场钩子还没执行，不触发主动切换。保留上一只出战记录。
    const auto& prev=c->getPet(t);
    c->prev_on_stage_slot[t]=old;
    c->prev_on_stage_elem[t]={prev.elementalAttributes[0],prev.elementalAttributes[1]};
    c->on_stage[t]=next;
    c->sync_on_stage_trait(t);
    return EffectResult::kOk;
}

void registerLeadExpel(BattleContext* c,int side,int slot){
    if(slot!=c->on_stage[side])return;
    constexpr auto when=State::GAME_START;
    Effect e(1357,0,side,-1,EffectArgs(std::vector<int>{side,slot}),leadExpel);
    auto once=std::make_unique<ContinuousEffect>(e,when,side,-1,c->roundCount);
    once->once_=true;
    c->passive_effects.register_effect(when,side,std::move(once),c->round_effect_valid_id[side]);
}

void split(BattleContext* c,int s,int& n){
    auto& p=c->getPet(s);
    auto* xin=find_mark(p,"辛");
    if(!xin || n<=0)return;
    // 篇目 L318、326。辛本轮已经耗尽时仍分担后续伤害，下一轮才进入永久免粉。
    const int share=int(1LL*n*60/100);
    if(xin->count<=0){
        auto it=p.on_stage_storage.find(fellRound);
        if(it!=p.on_stage_storage.end() && any_int_or(it->second)==c->roundCount)n-=share;
        return;
    }
    int take=std::min(xin->count,share);
    n-=take;
    xin->count-=take;
    if(!xin->count){
        p.on_stage_storage[fellRound]=c->roundCount;
    }
}
EffectResult enterXin(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a),t=1-s;
    auto& p=c->getPet(s);
    if(!find_mark(p,"辛")){
        p.marks.emplace_back(403,"辛",resolve_pet_max_hp(p));
        if(!c->is_boss_challenge && c->on_stage[s]==0 && c->roundCount<=1){
            p.on_stage_storage[leadLock]=c->rule_center_.grant_switch_lock(s,1357,t,1,c->roundCount,EffectScope::ON_STAGE,c->round_effect_valid_id[t]);
        }
    }
    // 辛付血看坚硬后的初伤，实际支付比例与其余减伤一起结算。
    c->register_damage_effect(DamagePhase::REDUCE_PCT,s,DamageEffectCategory::MITIGATE,
        [s](BattleContext* b,int){
            auto& d=b->resolvedDamage;
            if(d.defenderId!=s || !d.isRed)return;
            const int base=b->ws.guard_detect_happened[s]?b->ws.guard_detect_damage[s]:d.base;
            if(base<=0)return;
            int rest=base;
            split(b,s,rest);
            if(rest<base)d.reduce_extra_fraction(base-rest,base);
        });
    c->register_pink_damage_effect(PinkDamagePhase::FINAL,s,[s](BattleContext* b,int){
        if(b->resolvedPink.target==s)split(b,s,b->resolvedPink.final);
    });
    c->event_center_.register_watcher(EventType::EVENT_DEATH,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.target!=s || e.slot!=b->on_stage[s])return;
            auto& host=b->getPet(s);
            if(auto* xin=find_mark(host,"辛");xin && xin->count>0){
                // 篇目 L24、参考 onKo：本体先死只清辛，不触发辛耗尽的驱逐。
                xin->count=0;
            }
            host.soulmark_storage.try_emplace(blessing,b->roundCount);
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],1357);
    return EffectResult::kOk;
}
EffectResult turnXin(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a),t=1-s,fallen=0;
    for(auto& p:c->seerRobot[s].elfPets)if(p.id>0 && p.hp<=0 && !p.is_locked)++fallen;
    constexpr int temple[]={2607,2873,2987,3291,3311,3404,3512,3550,3661,3788,3888,4069,4677,4682,15519,1400899};
    bool hero=std::find(std::begin(temple),std::end(temple),c->getPet(t).id)!=std::end(temple);
    c->ws.dodge_rate[s]+=fallen*(hero?0.12f:0.06f);
    auto& p=c->getPet(s);
    int hp=get_mark_count(p,"辛"),max=resolve_pet_max_hp(p);
    p.on_stage_storage.erase(weakened);
    if(hp<=0){immunity(c,s,0);return EffectResult::kOk;}
    if(max>0)c->ws.damage_add_pct[s]+=10*((max-hp)*5/max);
    // 混元天尊 S3-2：附属异常也算（如渐冻），只在有 PP 的技能里抽一项。
    if(c->has_any_active_abnormal_status(s)){
        std::array<int,5> slots{};
        int n=0;
        for(int i=0;i<5;++i)if(c->getPet(t).skills[i].pp>0)slots[n++]=i;
        if(n)g_core->pp_zero_slot(c,t,slots[choose_soul_range(*c,1357,1,s,t,0,n-1)],s);
    }
    for(int i=0;i<6;++i)if(c->ability_levels[s][i]<0)p.on_stage_storage[weakened]=true;
    return EffectResult::kOk;
}
// Pure-query switch locks expire by absolute round. Retire the first-turn
// lock before the round counters are recounted, or 789 can break a stale lock.
EffectResult unlockXin(BattleContext* c,const EffectArgs& a){
    const int s=resolve_owner_from_args(c,a);
    auto& mem=c->getPet(s).on_stage_storage;
    if(auto it=mem.find(leadLock);it!=mem.end()){
        c->rule_center_.revoke(any_int_or(it->second));
        mem.erase(it);
    }
    return EffectResult::kOk;
}
// 战斗结束本轮前确定本体是否还活着。让已经离场或阵亡的天尊不能锁住对手下一手。
EffectResult finishXin(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);
    auto& p=c->getPet(s);
    if(p.on_stage_storage.erase(fellRound) && p.hp>0)expel(c,1-s);
    return EffectResult::kOk;
}
EffectResult endXin(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);
    if(c->getPet(s).on_stage_storage.count(weakened))
        g_core->deal_pink_damage(c,1-s,resolve_pet_max_hp(c->getPet(1-s))/4,DamageKind::PERCENT_VALUE,s);
    return EffectResult::kOk;
}
EffectResult inheritXin(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);
    int slot=c->find_mark_in_roster(s,1357);
    if(slot<0)return EffectResult::kOk;
    auto& store=c->seerRobot[s].elfPets[slot].soulmark_storage;
    if(!store.count(blessing))return EffectResult::kOk;
    int elapsed=c->roundCount-any_int_or(store.at(blessing));
    if(elapsed>0 && elapsed<=3){
        immunity(c,s,1);
        c->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),0,1,0,true,EffectScope::ON_STAGE,0,1357);
        c->ws.must_crit[s]=true;
    }
    return EffectResult::kOk;
}
}
SOUL_PRE_BATTLE(1357,PreBattlePhase::STAT_MODIFY,registerLeadExpel)
SOUL_PROGRAM(1357,{SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,&enterXin),
 SoulMarkNodeRef(State::BATTLE_ROUND_START,&turnXin),
 SoulMarkNodeRef(State::BATTLE_FIRST_MOVE_RIGHT,&inheritXin,false,false,SoulScope::ROSTER),
 SoulMarkNodeRef(State::BATTLE_ROUND_REDUCTION_ALL_ROUND_MINUS,&unlockXin),
 SoulMarkNodeRef(State::BATTLE_ROUND_END,&endXin),
 SoulMarkNodeRef(State::BATTLE_ROUND_COMPLETION,&finishXin)})
