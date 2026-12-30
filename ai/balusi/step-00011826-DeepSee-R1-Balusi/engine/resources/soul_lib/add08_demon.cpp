// 1317：未带荒予取回合开始快照；2395 在携带侧开启即时血线和异常判定。
#include "common.h"
#include "../add08_common.h"
namespace {
using namespace add08;
constexpr int dynamicKey=2395001,healthKey=1317001,saveKey=1317002;
bool live(BattleContext* c,int s){return c->getPet(s).soulmark_storage.contains(dynamicKey);}
int compare(BattleContext* c,int s){
    int x=c->getPet(s).hp,y=c->getPet(1-s).hp;
    return (x>y)-(x<y);
}
int blood(BattleContext* c,int s){
    return live(c,s)?compare(c,s):any_int_or(c->getPet(s).on_stage_storage[healthKey]);
}
EffectResult entry(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);
    if(!onstage_has_soul_mark(c,s,1317)||c->on_stage[s]!=a.int_args[2])return EffectResult::kOk;
    if(!c->is_boss_challenge)g_core->register_death_interceptor(c,DeathInterceptor{
        13170+s,s,false,[s](BattleContext* b,int side,int slot,int,DefeatCause){
            if(side!=s||b->on_stage[s]!=slot||!onstage_has_soul_mark(b,s,1317))return false;
            auto& p=b->getPet(s);
            if(!(live(b,s)?abnormal(b,s):any_int_or(p.on_stage_storage[saveKey])==b->roundCount))return false;
            // 基础版是当回合的快照；携带荒予时清异常会使下一次即时判定失败。
            p.hp=arg(b,s,0);
            g_core->dispel_active_anomalies(b,s);
            return true;
        }});
    // 同重生之翼。普通增减伤进共用加算槽，在同一次伤害管线结束前撤回。
    c->register_damage_effect(DamagePhase::GUARD_DETECT,s,DamageEffectCategory::AMP,[](BattleContext* b,int side){
        auto& d=b->resolvedDamage;
        if(!onstage_has_soul_mark(b,side,1317)||!d.isRed||d.final<=0)return;
        auto& m=b->getPet(side).on_stage_storage;
        if(d.attackerId==side&&blood(b,side)>0){
            b->ws.damage_add_pct[side]+=arg(b,side,1);
            m[1317003]=arg(b,side,1);
        }
        if(d.defenderId==side&&blood(b,side)<0){
            b->ws.damage_reduce_add[side][0]+=arg(b,side,4);
            m[1317004]=arg(b,side,4);
        }
    });
    c->register_damage_effect(DamagePhase::DETECT,s,DamageEffectCategory::AMP,[](BattleContext* b,int side){
        auto& m=b->getPet(side).on_stage_storage;
        b->ws.damage_add_pct[side]-=any_int_or(m[1317003]);
        b->ws.damage_reduce_add[side][0]-=any_int_or(m[1317004]);
        m.erase(1317003);m.erase(1317004);
    });
    return EffectResult::kOk;
}
// 库贝萨篇 S2、130017 T21：荒予本次的属性伤害也计入已损体力。
// 使用时发出的事件早于扣血。行动后按持有者本次上场的血线规则再判。
EffectResult after(BattleContext* c,const EffectArgs& a){
    const int s=resolve_owner_from_args(c,a), t=1-s;
    if(!onstage_has_soul_mark(c,s,1317)||c->on_stage[s]!=a.int_args[2]||
       c->skill_use_seq[s]==c->ws.skill_use_seq_round_start[s]||
       c->getPet(s).hp<=0||c->getPet(t).hp<=0||blood(c,s)<=0)
        return EffectResult::kOk;
    const int lost=resolve_pet_max_hp(c->getPet(t))-c->getPet(t).hp;
    if(lost>0){
        const int ratio=choose_soul_range(*c,1317,0,s,t,arg(c,s,2),arg(c,s,3));
        g_core->deal_pink_damage(c,t,lost*ratio/100,DamageKind::PERCENT_VALUE,s);
    }
    return EffectResult::kOk;
}
EffectResult start(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);
    if(!onstage_has_soul_mark(c,s,1317)||c->on_stage[s]!=a.int_args[2])return EffectResult::kOk;
    auto& mem=c->getPet(s).on_stage_storage;
    mem[healthKey]=compare(c,s);
    mem[saveKey]=abnormal(c,s)?c->roundCount:-1;
    return EffectResult::kOk;
}
EffectResult recover(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a);
    if(!onstage_has_soul_mark(c,s,1317)||c->on_stage[s]!=a.int_args[2])return EffectResult::kOk;
    if(c->getPet(s).hp>0&&blood(c,s)<0)
        g_core->heal_amount(c,s,choose_soul_range(*c,1317,1,s,s,arg(c,s,5),arg(c,s,6)));
    return EffectResult::kOk;
}
}
SOUL_PROGRAM(1317,{SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,entry),
    SoulMarkNodeRef(State::BATTLE_FIRST_AFTER_ACTION,after,false,false,SoulScope::STAGE,true),
    SoulMarkNodeRef(State::BATTLE_SECOND_AFTER_ACTION,after,false,false,SoulScope::STAGE,true),
    SoulMarkNodeRef(State::BATTLE_ROUND_START,start),SoulMarkNodeRef(State::BATTLE_ROUND_END,recover)});
