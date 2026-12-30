// 2549/2550/2553，effect_des 547。待命背包只读赛前快照，出战队友不计入门槛。
#include "common.h"
#include "add09_carrier.h"
#include "../gelaorui_runtime.h"
// 2553 的第一项标记由实际持有者使用。已有魂印沿用各自共享的资源和上限。
// 其余王只安装这次赠予的一层，不代替其魂印，也不让接替者继承单体标记。
#include "../diwang_runtime.h"
#include "../nutao_runtime.h"
#include "../monika_runtime.h"
#include "../oracle_runtime.h"
#include "../leichen_runtime.h"
#include "../add04_display.h"

namespace {
constexpr int giftBase=25530000;
int gift(const ElfPet& p,int key){
 auto it=p.soulmark_storage.find(giftBase+key);
 return it==p.soulmark_storage.end()?0:any_int_or(it->second);
}
EffectResult kingView(BattleContext* c,const EffectArgs& a){
 const int s=a.int_args[0],t=1-s;
 auto& p=c->getPet(s);
 const int mirror=gift(p,573),reverse=gift(p,467),ice=gift(p,471);
 if(mirror||reverse)for(int i=0;i<6;++i){
  auto& v=c->ws.view_levels[s][i];
  if(mirror&&v<c->ws.view_levels[t][i])v=std::max(mirror,c->ws.view_levels[t][i]);
  if(reverse&&v<0)v=std::max(reverse,-v);
 }
 if(ice){
  const bool own=c->has_any_active_abnormal_status(s);
  if((own||c->has_any_active_abnormal_status(t)) && c->ws.preemptive_level[t]>0 && c->ws.preemptive_level[t]<=ice*(own?3:1))
   c->ws.priority_nullified[t]=true;
 }
 return EffectResult::kOk;
}
EffectResult chenEnd(BattleContext* c,const EffectArgs& a){
 const int s=a.int_args[0];
 g_core->break_round_effects(c,1-s);
 g_core->clear_stat_boosts_as(c,1-s,s);
 g_core->apply_anomaly(c,1-s,int(AbnormalStatusId::Paralysis),-1,s);
 return EffectResult::kOk;
}
void teamNode(BattleContext* c,int s,State timing,EffectFn fn,bool once){
 // 先制必须等双方选择节点均已完成，放到最后一方的被动桶。
 const int owner=timing==State::BATTLE_FIRST_MOVE_RIGHT?1:s;
 Effect e(2553,0,owner,-1,EffectArgs(std::vector<int>{s}),fn);
 auto ce=std::make_unique<ContinuousEffect>(e,timing,owner,-1,c->roundCount);
 ce->scope_=EffectScope::TEAM;
 ce->once_=once;
 c->passive_effects.register_effect(timing,owner,std::move(ce),c->round_effect_valid_id[owner]);
}
void firstMark(BattleContext* c,int s,int slot){
 auto& q=c->seerRobot[s].elfPets[slot];auto& pub=c->plugin_storage;
 switch(q.soulMark.id){
 case 2411: diwang_add_zhang(c,s);break;
 case 2470:
  oracle_pub_set(pub,kOraclePubSundial+s,std::min(5,oracle_pub_get(pub,kOraclePubSundial+s)+1));
  break;
 case 2492:moni_set_law(c,s,moni_pub_get(pub,kMoniPubLv+s)+1);break;
 case 2343:
  // 353：未满八下场清。登场魂印会清上次在场的水，场下所得要在清理后合入。
  q.soulmark_storage[giftBase+353]=1;
  c->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,s,c->roundCount,0,false,
   [s,slot](BattleContext* b,const BattleEvent& e){
    if(e.actor!=s||b->on_stage[s]!=slot||!b->getPet(s).soulmark_storage.erase(giftBase+353))return;
    auto& st=b->plugin_storage;
    const int water=std::min(8,nutao_effective_water(st,s)+1);
    nutao_pub_set(st,kNutaoPubWater+s,water);
    if(water==8)nutao_pub_set(st,kNutaoPubWaterLock+s,8);
   },WatcherScope::TEAM);
  break;
 case 2548:
  chenlv_set(pub,s,chenlv_of(pub,s)+1);
  teamNode(c,s,State::BATTLE_OLD_ROUND_END_2,chenEnd,true);
  break;
 case 2215:
  q.soulmark_storage[giftBase+253]=1;
  c->register_pink_damage_effect(PinkDamagePhase::AMP,s,[](BattleContext* b,int owner){
   auto& d=b->resolvedPink;
   if(d.actor==owner)d.final+=d.final*gift(b->getPet(owner),253)/10;
  },EffectScope::TEAM,BattleCallbackCopy::Audited);
  break;
 case 2220:
  q.soulmark_storage[giftBase+261]=1;
  c->event_center_.register_watcher(EventType::EVENT_HIT,s,c->roundCount,0,false,
   [s,slot](BattleContext* b,const BattleEvent& e){
    if(e.actor==s&&b->on_stage[s]==slot&&executed_skill_is_attack(b,s))
     g_core->deal_true_damage(b,1-s,80*gift(b->getPet(s),261),s);
   },WatcherScope::TEAM);
  break;
 case 2511:
  q.soulmark_storage[giftBase+519]=1;
  c->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),1ULL<<int(AbnormalStatusId::Paralysis),
   0,2553,false,EffectScope::TEAM,0,2553,ImmunityTier::Modern,
   [s,slot](const BattleContext* b,int){return b->on_stage[s]==slot&&gift(b->seerRobot[s].elfPets[slot],519)>0;});
  break;
 case 2427:q.soulmark_storage[giftBase+467]=1;break;
 case 2341:q.soulmark_storage[giftBase+471]=1;break;
 case 2555:q.soulmark_storage[giftBase+573]=1;break;
 }
}
}
ADD04_DISPLAY_INT(25530253,"灵茉之芯")
ADD04_DISPLAY_INT(25530261,"秽黯之根")
ADD04_DISPLAY_INT(25530353,"场下获得的永恒之水")
ADD04_DISPLAY_INT(25530467,"逆命之威")
ADD04_DISPLAY_INT(25530471,"寂杀之魄")
ADD04_DISPLAY_INT(25530519,"九劫之痕")
ADD04_DISPLAY_INT(25530573,"弥沦之镜")
namespace {
EffectResult shock(BattleContext* c,const EffectArgs& a){
    auto x=a.int_args;int s=x[0];
    if(c->is_second_mover(s) || !anomaly_triggered(g_core->apply_anomaly_checked(
           c,1-s,x[3],random_anomaly_duration(),s,x[2],ChanceSource::Skill)))
        c->ws.damage_reduce_add[s][0]+=x[4];
    return EffectResult::kOk;
}
EffectResult critThunder(BattleContext* c,const EffectArgs& a){
    c->ws.must_crit[a.int_args[0]]=true;
    return EffectResult::kOk;
}
EffectResult addCai(BattleContext* c,const EffectArgs& a){
    auto x=a.int_args;int s=x[0],t=x[1],n=gla_cai_get(g_core,c,t)+x[2];
    gla_cai_set(g_core,c,t,std::min(3,n));
    if(n>3)register_next_rounds_effect(c,State::BATTLE_ROUND_START,s,2550,x[3],{s,t},critThunder);
    return EffectResult::kOk;
}
EffectResult sacrifice(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];auto& p=c->getPet(s);
    if(!p.soulmark_storage.emplace(40042553,true).second)return EffectResult::kOk;
    int kings=1;
    if(c->standby_initialized)for(int i=0;i<6;++i)
        if(c->standby_pet_ids[s][i]>0&&c->standby_is_spirit_king[s][i])++kings;
    p.hp=kings>5?1:0;
    g_core->seal_skill(c,s,1-s,2553,true,true,1,0,true,-1,EffectScope::TEAM,false,100,false);
    for(int i=0;i<6;++i){
        auto& q=c->seerRobot[s].elfPets[i];
        if(q.id<=0||!q.is_spirit_king)continue;
        if(i!=c->on_stage[s]&&q.hp>0){
            q.hp=q.numericalBase[NumericalPropertyIndex::HP];
            for(int k=0;k<5;++k)g_core->pp_restore_slot(c,s,i,k);
        }
        if(kings>=5&&q.hp>0&&i!=c->on_stage[s])firstMark(c,s,i);
    }
    if(kings>=5){
        teamNode(c,s,State::BATTLE_FIRST_MOVE_RIGHT,kingView,false);
        int n=gla_pub_get(c->plugin_storage,kGlaPubTing+s);
        gla_pub_set(c->plugin_storage,kGlaPubTing+s,std::min(6,n+1));
    }
    return EffectResult::kOk;
}
}
SKILL_EFFECT(2549,shock)
SKILL_EFFECT(2550,addCai)
SKILL_EFFECT(2553,sacrifice)
STATE_DISPLAY(40042553,"天冕奉世已使用","bool")
