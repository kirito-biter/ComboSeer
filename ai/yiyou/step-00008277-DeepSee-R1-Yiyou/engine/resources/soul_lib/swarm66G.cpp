#include <effects/next_anomaly_conversion.h>
// effect_icon 1763 / 1639 / 2133, effect_des 237 / 175. 实战复现见 15600–15604。
#include "add14_common.h"
#include <primitives/battle_primitives.h>
namespace {
using namespace add14;
constexpr auto stageScope=EffectScope::ON_STAGE;
constexpr auto copyable=BattleCallbackCopy::Audited;
bool used_attack(C* c,int s) {
    return c->skill_use_seq[s]>c->ws.skill_use_seq_round_start[s] &&
        c->ws.skill_type_view[s]!=int(SkillType::Attribute);
}
bool landed(ApplyAnomalyResult r) {
    return r==ApplyAnomalyResult::SUCCESS || r==ApplyAnomalyResult::DURATION_EXTENDED ||
           r==ApplyAnomalyResult::REPLACED_EXISTING || r==ApplyAnomalyResult::CONVERTED;
}
// 万里春·北鸟。入场混乱不消耗「下次」。记录用 id+1，麻痹是 0。
constexpr int record=215701, chorus=215703;
STATE_DISPLAY(215701,"北鸟异常记录（编号加一）","int")

STATE_DISPLAY(215703,"万里春啼待附加数","int")
constexpr int confusion=int(AbnormalStatusId::Confusion);
R bird_enter(C* c,A a){
    int s=a.int_args[0];
    for(int t:{s,1-s})g_core->apply_anomaly(c,t,confusion,2,s);
    auto& pet=c->getPet(s);
    next_anomaly::arm(pet,confusion,pet.soulMark.args.owned_int_args.at(0),record);
    c->register_damage_effect(DamagePhase::REDUCE_PCT,s,DamageEffectCategory::MITIGATE,
        [](C* b,int owner){
            auto& d=b->resolvedDamage;
            if(d.defenderId==owner && d.isRed && !d.isDirect && !read(b,owner,record))
                d.reduce_general(30);
        },stageScope,copyable);
    return ok;
}
R bird_after(C* c,A a){
    int s=a.int_args[0],id=read(c,s,record)-1;
    if(id>=0 && used_attack(c,s) && !landed(g_core->apply_anomaly(c,1-s,id,-1,s)))
        seal(c,s,2157,true,false,2);
    return ok;
}
R bird_end(C* c,A a){
    int s=a.int_args[0],rounds=0;
    const auto& v=c->getPet(s).soulMark.args.owned_int_args;
    std::vector<int> active[2];
    for(int t:{s,1-s})for(int i=0;i<kOfficialAbnormalStatusSlotCount;++i){
        int n=g_core->get_abnormal_status_end_round(c,t,i)-c->roundCount;
        if(n>0){
            active[t].push_back(i);
            rounds+=n;
        }
    }
    if(rounds)g_core->heal_amount(c,s,rounds*v.at(2));
    if(rounds<=v.at(3))return ok;
    int count=0;
    for(int t:{s,1-s})if(!active[t].empty())
        count+=g_core->cure_anomalies(c,t,active[t].data(),int(active[t].size()));
    if(!count)return ok;
    for(int i=0;i<count;++i)all(c,1-s,-v.at(4));
    put(c,s,chorus,count);
    c->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,s,c->roundCount,2,false,
        [s,when=c->roundCount+1](C* b,const BattleEvent& e){
            int n=read(b,s,chorus);
            if(e.actor==s || b->roundCount!=when || n<=0)return;
            put(b,s,chorus,0);
            auto pool=anomaly_pool_all();
            std::erase_if(pool,[](int id){return is_restriction_abnormal_status(AbnormalStatusId(id));});
            auto hit=g_core->attach_random_anomalies(b,1-s,pool,n,100,s,ChanceSource::SoulMark);
            int id=read(b,s,record)-1;
            if(hit.landed && id>=0 && b->getPet(s).hp>0){
                put(b,s,record,0);
                g_core->apply_anomaly(b,1-s,id,-1,s);
            }
        },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2157,copyable);
    return ok;
}
SOUL_PROGRAM(2157,{ADD14_NODE(OPERATION_ENTER_EXIT_STAGE,bird_enter),
    ADD14_NODE(BATTLE_FIRST_AFTER_ACTION,bird_after),ADD14_NODE(BATTLE_SECOND_AFTER_ACTION,bird_after),
    ADD14_NODE(BATTLE_ROUND_END,bird_end)})

// 天奔流·东辉。登场后的第一次回合开始取快照，攻击后断回合和战阶末护盾分开。
constexpr int first=202501, eligible=202502, shieldDue=202503, reduction=202504;
STATE_DISPLAY(202501,"东辉待首回合","int")
STATE_DISPLAY(202502,"天奔流首轮断回合","int")
STATE_DISPLAY(202503,"天奔流待加盾","int")
STATE_DISPLAY(202504,"天奔流固伤与百分伤减幅","int")
R sun_enter(C* c,A a){
    int s=a.int_args[0];
    put(c,s,first,1);
    c->register_pink_damage_effect(PinkDamagePhase::REDUCE_EXTRA,s,[](C* b,int owner){
        auto& d=b->resolvedPink;
        if(d.target==owner)d.final=d.final*(100-read(b,owner,reduction))/100;
    },stageScope,copyable);
    return ok;
}
R sun_start(C* c,A a){
    int s=a.int_args[0];
    put(c,s,eligible,read(c,s,first)&&!boosted(c,1-s));
    put(c,s,first,0);
    put(c,s,shieldDue,0);
    return ok;
}
R sun_after(C* c,A a){
    int s=a.int_args[0];
    if(!read(c,s,eligible) || !used_attack(c,s))return ok;
    put(c,s,shieldDue,1);
    if(g_core->break_round_effects(c,1-s)==BreakResult::SUCCESS)
        g_core->apply_anomaly_checked(c,1-s,int(AbnormalStatusId::Fatigue),-1,s,
            c->getPet(s).soulMark.args.owned_int_args.at(1),ChanceSource::SoulMark);
    return ok;
}
R sun_end(C* c,A a){
    int s=a.int_args[0];
    auto& p=c->getPet(s);
    const auto& v=p.soulMark.args.owned_int_args;
    if(read(c,s,shieldDue))p.shield_bank_.add(ShieldBank::kSoulShieldPriority,
        resolve_pet_max_hp(p)/v.at(0),2025,0);
    int n=0;
    for(const auto& move:p.skills)n+=move.pp<move.maxPP;
    put(c,s,reduction,std::min(100,n*v.at(2)));
    if(n!=int(p.skills.size()))return ok;
    g_core->pp_restore(c,s,v.at(3),false);
    g_core->clear_stat_boosts(c,1-s);
    g_core->heal_amount(c,s,resolve_pet_max_hp(p)/v.at(4));
    uint64_t mask=0;
    std::vector<int> ids;
    for(int i=0;i<kOfficialAbnormalStatusSlotCount;++i)
        if(abnormal_status_kind(AbnormalStatusId(i))==AbnormalStatusKind::Debuff){
            ids.push_back(i);
            mask|=1ULL<<i;
        }
    g_core->cure_anomalies(c,s,ids.data(),int(ids.size()));
    c->rule_center_.grant_immune(s,int(ImmunityType::ANOMALY),coverage_all(),mask,
        1+v.at(5),c->roundCount,2025,true,stageScope,c->on_stage[s],0,2025);
    return ok;
}
SOUL_PROGRAM(2025,{ADD14_NODE(OPERATION_ENTER_EXIT_STAGE,sun_enter),ADD14_NODE(BATTLE_ROUND_START,sun_start),
    ADD14_NODE(BATTLE_FIRST_AFTER_ACTION,sun_after),ADD14_NODE(BATTLE_SECOND_AFTER_ACTION,sun_after),
    ADD14_NODE(BATTLE_ROUND_END,sun_end)})

// 塞壬斯。「点」改面板而非强化，跨上下场累计，只计成功增长的回合。
constexpr int growth=254301;
STATE_DISPLAY(254301,"塞壬斯已成长次数","int")
R steel_start(C* c,A a){
    int s=a.int_args[0];
    auto& p=c->getPet(s);
    auto& n=p.soulmark_storage[growth];
    int k=any_int_or(n);
    if(k>=50)return ok;
    const auto& v=p.soulMark.args.owned_int_args;
    if(landed(g_core->apply_anomaly_checked(c,s,v.at(1),-1,s,v.at(0),ChanceSource::SoulMark)))return ok;
    n=++k;
    for(int i=0;i<6;++i){
        p.numericalBase.arr[i]+=k;
        p.numericalProperties.arr[i]+=k;
        c->ws.battle_attrs[s].arr[i]+=k;
    }
    return ok;
}
SOUL_PROGRAM(2543,{ADD14_NODE(BATTLE_ROUND_START,steel_start)})
}
