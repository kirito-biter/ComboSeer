// effect_icon 1328。只按攻击实扣回血，满血时也会触发不足阈值的补偿。
#include "common.h"
namespace {
EffectResult oscar(BattleContext* c,const EffectArgs& a){
    if(c->is_boss_challenge)return EffectResult::kOk;
    int s=a.int_args[0],t=1-s;
    auto& p=c->getPet(s);
    if(c->on_stage[s]!=a.int_args[2] || (p.soulMark.id!=1328))return EffectResult::kOk;
    auto& mem=p.soulmark_storage;
    const auto& row=p.soulMark.args.owned_int_args;
    bool boosted=any_int_or(mem[132801],-1)==c->roundCount;
    if(c->currentState==State::BATTLE_FIRST_MOVE_RIGHT){
        if(boosted)c->ws.damage_add_pct[s]+=row.at(2);
        int i=c->roundChoice[t][1];
        if(c->roundChoice[t][0]==1 && i>=0 && i<5 && c->getPet(t).skills[i].type==SkillType::Attribute){
            bool seal=mem.count(212500) || any_int_or(mem[132802]) ||
                      roll_soul_percent(*c,1328,0,s,t,row.at(3));
            mem[132802]=int(!seal);
            if(seal)g_core->seal_skill(c,s,t,1328,true,false,1,1,true,c->on_stage[s],
                EffectScope::ON_STAGE,false,row.at(4),false);
        }
    }else{
        int damage=c->ws.round_taken_attack_damage[t];
        // 总账 3425 S1-1：命中但被盾全挡也算低恢复，未命中和属性技不算。
        if(p.hp>0 && c->ws.skill_exec_result[s]==SkillExecResult::HIT &&
           c->ws.skill_type_view[s]!=int(SkillType::Attribute)){
            int before=p.hp;
            g_core->heal_amount(c,s,damage*row.at(0)*(boosted?2:1)/100);
            if(p.hp-before<row.at(1))mem[132801]=c->roundCount+1;
        }
    }
    return EffectResult::kOk;
}
}
SOUL_PROGRAM(1328,{SoulMarkNodeRef(State::BATTLE_FIRST_MOVE_RIGHT,oscar),
                   SoulMarkNodeRef(State::BATTLE_FIRST_AFTER_ACTION,oscar),
                   SoulMarkNodeRef(State::BATTLE_SECOND_AFTER_ACTION,oscar)})
