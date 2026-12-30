// 2511, DES 519–522. Per-entry grants expire with their bearer.
#include "common.h"
#include "../add11_shared.h"
namespace {
using namespace add11;
constexpr int high=2511001,boost=2511002,slow=2511003,victim=2511004;
void protect(BattleContext* c,int s,int key){
    c->grant_immunity(s,ImmunityType::ANOMALY,coverage_all(),1ULL<<(key==thunder?0:22),0,key,false,EffectScope::ON_STAGE,0,key);
}
void convert(BattleContext* c,int s,int key){
    int target=key==thunder?s:1-s;
    std::vector<int> clear;
    for(int i=0;i<=kOfficialAbnormalStatusMaxId;++i){
        bool match=key==thunder?abnormal_status_kind(i)==AbnormalStatusKind::Debuff
                               :is_effect_subsidiary_abnormal_status(static_cast<AbnormalStatusId>(i));
        if(match && g_core->has_active_anomaly(c,target,i))clear.push_back(i);
    }
    // DES 310: transformation does not attach a new status and cannot be reflected.
    if(!clear.empty()){
        for(int i:clear)g_core->set_abnormal_status_end_round(c,target,i,c->roundCount);
        // 519/520 在自然扣减后转化。454 已补过冻结回合，转化不能缩短原有雷解或烧伤。
        const int id=key==thunder?42:2;
        int end=c->roundCount+3;
        if(c->is_anomaly_rounds_frozen(target))
            end=std::max(end,g_core->get_abnormal_status_end_round(c,target,id));
        g_core->set_abnormal_status_end_round(c,target,id,end);
    }
}
// Keep the temporary pair on its recipient only. TEAM avoids removal by a
// round break, while the entry epoch rejects a second switch in the window.
EffectResult inherited(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    if(c->watcher_valid_id[s]==a.int_args[1] && c->roundCount<a.int_args[2]){
        convert(c,s,thunder);
        convert(c,s,fire);
    }
    return EffectResult::kOk;
}
void leave(BattleContext* c,int s){
    auto& p=c->getPet(s);
    int pairs=std::min(layer(p,thunder),layer(p,fire));
    layer(p,thunder)=layer(p,fire)=pairs;
    if(!pairs)return;
    c->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,s,c->roundCount,1,false,
        [s,pairs,slot=c->on_stage[s]](BattleContext* b,const BattleEvent& e){
            // 同回合可能连续补位，只有直接接替者继承。
            if(e.actor!=s || b->prev_on_stage_slot[s]!=slot)return;
            // 事件在离开补位时点后才派发，不能看 currentState。阵亡补位从下一回合起算。
            const int start=b->roundCount+(e.switch_cause==static_cast<int>(SwitchCause::DEATH));
            const int end=start+pairs;
            local(b->getPet(s),2511521)=end;
            // DES 519/520 继承从登场算，不再按上一只的后出手顺延（同 1716）。
            for(int key:{thunder,fire})
                b->rule_center_.grant_immune(s,int(ImmunityType::ANOMALY),coverage_all(),
                    1ULL<<(key==thunder?0:22),pairs,start,
                    key,false,EffectScope::ON_STAGE,-1,0,key);
            constexpr State st=State::BATTLE_ROUND_REDUCTION_NEW_ROUND_END;
            Effect effect(2511,0,s,-1,EffectArgs(std::vector<int>{s,b->watcher_valid_id[s],end}),inherited);
            auto tick=std::make_unique<ContinuousEffect>(effect,st,s,-1,b->roundCount);
            tick->scope_=EffectScope::TEAM;
            tick->source_id_=2511521;
            b->register_skill_effect(st,s,std::move(tick));
        },WatcherScope::TEAM,0,2511);
}
EffectResult enter(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0];
    auto& p=c->getPet(s);
    for(int key:{thunder,fire})if(layer(p,key))protect(c,s,key);
    return EffectResult::kOk;
}
EffectResult king(BattleContext* c,const EffectArgs& a){
    int s=a.int_args[0],t=1-s;
    auto& p=c->getPet(s);auto& q=c->getPet(t);
    int& bolts=layer(p,thunder);int& flames=layer(p,fire);
    auto add=[&](int id){int& n=layer(p,id);n=std::min(3,n+1);protect(c,s,id);};
    auto afflict=[&](int side,int id,int turns){return landed(g_core->apply_anomaly(c,side,id,turns,s));};
    switch(c->currentState){

    case State::BATTLE_ROUND_START:
        local(p,high)=p.hp>q.hp;
        if(local(p,victim)!=c->watcher_valid_id[t])local(p,slow)=0;
        break;
    case State::BATTLE_FIRST_MOVE_RIGHT:
        if(attack(c,s))c->ws.preemptive_level[s]+=local(p,high)+(local(p,boost)>0?2:0);
        if(local(p,slow)>0 && c->roundChoice[t][0]==1 && !attack(c,t)){
            c->ws.preemptive_level[t]-=2;
            c->rule_center_.grant_attach_ban(s,2511,t,RuleCenter::kAttachBanAnomaly,coverage_all(),1,c->roundCount);
        }
        break;
    case State::BATTLE_FIRST_AFTER_ACTION:
    case State::BATTLE_SECOND_AFTER_ACTION:
        // 格劳恩斯篇 S1-1，攻击使用后才获得雷解，不能被本次云烨竭天先行解除。
        if(used(c,s)&&local(p,high)&&attack(c,s)){
            if(afflict(s,42,3))add(thunder);
            else afflict(t,22,3);
        }
        if(used(c,s)&&attack(c,s)&&local(p,boost)>0){
            --local(p,boost);
            afflict(t,22,random_anomaly_duration());
        }
        break;
    case State::BATTLE_ROUND_END:
        if(p.hp>0&&p.hp<q.hp){
            if(afflict(t,0,3))afflict(t,2,3);
            else add(fire);
        }
        break;
    case State::BATTLE_ROUND_REDUCTION_NEW_ROUND_END:
        for(int key:{thunder,fire})if(layer(p,key))convert(c,s,key);
        break;
    case State::BATTLE_OLD_ROUND_END_2:
        if(local(p,slow)>0 && used(c,t) && c->ws.skill_type_view[t]==int(SkillType::Attribute))--local(p,slow);
        if(c->has_any_active_abnormal_status(s)||c->has_any_active_abnormal_status(t))g_core->heal_amount(c,s,cap(p)/3);
        if(p.hp>q.hp&&!g_core->has_active_anomaly(c,s,42)){
            local(p,slow)=2;local(p,victim)=c->watcher_valid_id[t];
        }
        if(p.hp<q.hp&&!g_core->has_active_anomaly(c,t,2))local(p,boost)=2;
        break;
    case State::BATTLE_OPPONENT_DEFEAT_STATUS:
        if(q.hp>0 && local(p,2487)==c->roundCount+1){
            // SE 2487，格劳恩斯篇 0:3 → 1:2。与 gelaonsiAverageMarks 一致，
            // 奇数的余层留给原来层数较多的一种，不因配平凭空消失。
            const int shift=(bolts-flames)/2;
            bolts-=shift;
            flames+=shift;
            for(int key:{thunder,fire}){
                if(layer(p,key))protect(c,s,key);
                else c->revoke_immunity(s,key);
            }
        }
        if(find_defeated_foe_slot(c,s)>=0 && local(p,2481)){
            local(p,2481)=0;
            int n=std::min(bolts,flames);
            c->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,s,c->roundCount,1,false,
                [s,t,n,slot=c->on_stage[t]](BattleContext* b,const BattleEvent& e){
                    if(e.actor!=t || b->prev_on_stage_slot[t]!=slot)return;
                    constexpr int ids[]={28,0,22};
                    for(int i=0;i<n;++i){
                        g_core->apply_anomaly(b,t,ids[i],random_anomaly_duration(),s);
                        g_core->drain_hp(b,s,t,10);
                    }
                },WatcherScope::ON_STAGE,c->watcher_valid_id[s],2481);
        }
        break;
    default:break;
    }
    return EffectResult::kOk;
}
#define KING(st) SoulMarkNodeRef(State::st,king,false,false,SoulScope::STAGE,true)
SOUL_PROGRAM(2511,{SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,enter,false,false,SoulScope::STAGE,true),KING(BATTLE_ROUND_START),KING(BATTLE_FIRST_MOVE_RIGHT),
    KING(BATTLE_FIRST_AFTER_ACTION),KING(BATTLE_SECOND_AFTER_ACTION),KING(BATTLE_ROUND_END),
    KING(BATTLE_ROUND_REDUCTION_NEW_ROUND_END),KING(BATTLE_OLD_ROUND_END_2),KING(BATTLE_OPPONENT_DEFEAT_STATUS)});
SOUL_MARK_HOOKS(2511,nullptr,leave);
}
// 插件产生的层数由同一插件解码，避免跨动态库 any_cast 使面板显示问号。
namespace {
bool display_layers(const std::any& value, DecodedValue& out){
    const auto* count=std::any_cast<int>(&value);
    if(!count)return false;
    std::snprintf(out.text,sizeof(out.text),"%d",*count);
    return true;
}
}
STATE_DISPLAY_FN(2511519,"九劫之痕",display_layers)
STATE_DISPLAY_FN(2511520,"百炼之炎",display_layers)
STATE_DISPLAY(2511002,"剩余攻击先制次数","int")
STATE_DISPLAY(2511003,"剩余属性压制次数","int")
