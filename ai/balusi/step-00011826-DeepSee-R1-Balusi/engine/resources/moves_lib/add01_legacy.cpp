// effect_info 1212,2255. 见 test/scenario/scenario_10100_add01_long.cpp
#include "limited_skill.h"
namespace {
// 仅封当时的对手，按被封者的登场版本校验。ON_STAGE 随施放者离场清掉，TEAM 不清。
void seal_current(BattleContext* ctx,int source,int effect,SealKind kind,int count,EffectScope scope=EffectScope::ON_STAGE){
    const int target=1-source;
    ctx->rule_center_.grant_seal(source,ctx->on_stage[source],effect,target,kind,count,0,false,
        scope,[target,epoch=ctx->watcher_valid_id[target]](BattleContext* b,int,int,bool){
            return b->watcher_valid_id[target]==epoch;
        });
}
EffectResult legacy(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(ctx && a.int_args && a.int_count>=5,1212,a,"missing legacy arguments");
    const int s=a.int_args[0], n=a.int_args[2], rounds=a.int_args[3], pct=a.int_args[4];
    const int slot=ctx->on_stage[s];
    // TEAM 跨越阵亡。对手先补位不能消耗己方的传承。
    limited_skill::watch(ctx,s,1212,EventType::EVENT_ENTER_STAGE,WatcherScope::TEAM,0,
        [s,n,rounds,pct](BattleContext* b,const BattleEvent& e) {
            if(e.actor!=s) return false;
            seal_current(b,s,1212,SealKind::SEAL_ATTACK,n);
            register_next_rounds_effect(b,State::BATTLE_ROUND_START,s,1212,rounds,
                {s,1-s,pct},&effect_set_damage_amp_extra);
            return true;
        });
    ctx->getPet(s).hp=0;
    g_core->defeat_pet(ctx,s,slot,1-s,DefeatCause::HP_CONSUME);
    return EffectResult::kOk;
}
EffectResult bind_dragon(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(ctx && a.int_args && a.int_count>=3,2255,a,"missing element");
    const int s=a.int_args[0], t=1-s, type=a.int_args[2];
    auto& view=ctx->ws.view_elementalAttributes[t];
    if(view[0]==type || view[1]==type){
        //
        seal_current(ctx,s,2255,SealKind::SEAL_ALL,1,EffectScope::TEAM);
    } else {
        // 有效系别随任一方退场复原。目标换下由 FSM 重建，来源换下在这里恢复。
        const int x=ctx->elf_element_view[t][0], y=ctx->elf_element_view[t][1];
        const int epoch=ctx->watcher_valid_id[t];
        view[0]=ctx->elf_element_view[t][0]=type;
        view[1]=ctx->elf_element_view[t][1]=0;
        limited_skill::watch(ctx,s,2255,EventType::EVENT_ENTER_STAGE,WatcherScope::TEAM,0,
            [s,t,x,y,epoch,type](BattleContext* b,const BattleEvent& e) {
                if(e.actor!=s) return false;
                if(b->watcher_valid_id[t]!=epoch || b->elf_element_view[t][0]!=type) return true;
                b->ws.view_elementalAttributes[t][0]=b->elf_element_view[t][0]=x;
                b->ws.view_elementalAttributes[t][1]=b->elf_element_view[t][1]=y;
                return true;
            });
    }
    return EffectResult::kOk;
}
}
SKILL_EFFECT(1212,legacy)
SKILL_EFFECT(2255,bind_dragon)
