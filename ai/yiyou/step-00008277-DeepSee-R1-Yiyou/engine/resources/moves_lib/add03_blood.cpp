// effect_info 2367,2440. 29346/29193 分母不同，38383/38348 比率与窗口不同。
// 未造成伤害按实际扣血判断，证据见 docs/add-03.log。
#include "limited_skill.h"
namespace {
void lock(BattleContext* ctx,int owner,int id,int rounds){
    // 本轮切换已经提交，下一次选人开始计数。
    ctx->rule_center_.grant_switch_lock(owner,id,1-owner,rounds,ctx->roundCount+1,
                                     EffectScope::ON_STAGE,ctx->round_effect_valid_id[1-owner]);
    // 百罗鬼帝 2367、2440 和狂沙之主 2440：只随受术者离场或被断解除。
}
bool abnormal(BattleContext* ctx,int s){
    for(int i=0;i<=kOfficialAbnormalStatusMaxId;++i)
        if(g_core->has_active_anomaly(ctx,s,i))return true;
    return false;
}
EffectResult blood(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=5 && a.int_args[4]>0,2367,a,"缺强化、锁换或回血参数");
    const auto v=a.int_args;
    const int s=v[0],t=1-s;
    const bool mine=abnormal(ctx,s),theirs=abnormal(ctx,t);
    all_stats_up(ctx,s,v[2]*(mine&&theirs?2:1));
    if(theirs){
        g_core->dispel_active_anomalies(ctx,t);
        lock(ctx,s,2367,v[3]);
    }
    if(mine){
        g_core->dispel_active_anomalies(ctx,s);
        heal_max_hp_fraction(ctx,s,v[4]);
        for(int i=0;i<6;++i){
            auto& p=ctx->seerRobot[s].elfPets[i];
            if(i==ctx->on_stage[s] || p.hp<=0)continue;
            const int cap=p.numericalBase[NumericalPropertyIndex::HP];
            if(cap>p.hp)p.hp=std::min(cap,p.hp+cap/v[4]);
        }
    }
    return EffectResult::kOk;
}
EffectResult leech(BattleContext* ctx,const EffectArgs& a){
    EFFECT_ARG_GUARD(a.int_count>=4,2440,a,"缺回复比例或锁换回合");
    const int s=a.int_args[0];
    // 百罗鬼帝篇 M2-5：未击败在双方行动和死亡判定后结算，不能在技能回血封锁期提前回。
    constexpr auto phase=State::BATTLE_OPPONENT_DEFEAT_STATUS;
    Effect e(2440,0,s,0,EffectArgs(std::vector<int>(a.int_args,a.int_args+4)),
        [](BattleContext* ctx,const EffectArgs& a){
        const int s=a.int_args[0];
        if(ctx->getPet(s).hp<=0||ctx->getPet(1-s).hp<=0)return EffectResult::kOk;
        const int damage=ctx->ws.round_taken_attack_damage[1-s];
        if(damage>0)g_core->heal_amount(ctx,s,damage*a.int_args[2]/100);
        else lock(ctx,s,2440,a.int_args[3]);
        return EffectResult::kOk;
    });
    ctx->register_skill_effect(phase,s,std::make_unique<ContinuousEffect>(e,phase,s,1,ctx->roundCount));
    return EffectResult::kOk;
}
SKILL_EFFECT(2367,blood)
SKILL_EFFECT(2440,leech)
}
