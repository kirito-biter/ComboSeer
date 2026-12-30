#include "../moves_lib/add09_carrier.h"
// effectDes 420–425。幕属于一方；染色只改变下一次入场结算，不追溯当前精灵。
// https://wiki.biligame.com/seer/涂蝶
namespace curtain_entry {
constexpr int original=48610410;
struct Red {
    int id,slot,old;
    bool control;
    void write(ElfPet& p,int pct) const {
        if(control) p.resistance.setControlSlot(slot,id,pct);
        else p.resistance.setUncontrolSlot(slot,id,pct);
    }
};
void red(ElfPet& p) {
    Red best{};
    int ties=0;
    for(bool control:{true,false}) for(int i=0;i<kResistanceSlotCount;++i){
        const auto [id,pct]=control?p.resistance.getControlSlot(i):p.resistance.getUncontrolSlot(i);
        if(pct>best.old){best={id,i,pct,control};ties=1;}
        else if(pct==best.old) ++ties;
    }
    if(best.old<=0 || ties!=1) return;
    p.soulmark_storage[original]=best;
    best.write(p,std::min(100,best.old+20));
}
void apply(BattleContext* c,int s){
    auto& p=c->getPet(s);
    switch(tudie::curtain_color(c->plugin_storage,s)){
    case tudie::kWhite:
        if(p.hp>=100) g_core->deal_true_damage(c,s,p.hp/100,s);
        break;
    case tudie::kRed: red(p); break;
    case tudie::kBlue:
        g_core->apply_anomaly(c,s,int(AbnormalStatusId::Resolution),1,s);
        break;
    case tudie::kYellow:
        c->register_damage_effect(DamagePhase::BLOCK,s,DamageEffectCategory::BLOCK,
            [start=c->roundCount](BattleContext* b,int side){
                auto& d=b->resolvedDamage;
                if(d.defenderId==side && d.isRed && d.isCrit && !d.skip_routine_block &&
                   b->roundCount-start<2 && !b->ws.attack_credential[d.attackerId].ignore_attack_immunity)
                    d.final=0;
            });
        break;
    case tudie::kBlack:{
        auto r=g_core->apply_anomaly(c,s,int(AbnormalStatusId::Berserk),1,1-s);
        if(anomaly_triggered(r)) break;
        c->register_damage_effect(DamagePhase::AMP_EXTRA,s,DamageEffectCategory::AMP,
            [start=c->roundCount](BattleContext* b,int side){
                auto& d=b->resolvedDamage;
                if(d.attackerId==side && d.isRed && !d.skip_routine_block && b->roundCount-start<3)
                    d.final/=2;
            });
        c->register_pink_damage_effect(PinkDamagePhase::AMP,s,[start=c->roundCount](BattleContext* b,int side){
            auto& d=b->resolvedPink;
            if(d.actor==side && d.target!=side && b->roundCount-start<3) d.final/=2;
        });
        break;
    }
    default: break;
    }
}
void install(BattleContext* c,int s){
    // 双方都带涂蝶时，每个场地只结算一次。
    if(!c->plugin_storage.emplace(48610420+s,true).second) return;
    c->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.actor!=s) return;
            for(auto& prev:b->seerRobot[s].elfPets){
                auto& mem=prev.soulmark_storage;
                if(auto it=mem.find(original);it!=mem.end()){
                    std::any_cast<const Red&>(it->second).write(prev,std::any_cast<const Red&>(it->second).old);
                    mem.erase(it);
                }
            }
            apply(b,s);
        },WatcherScope::TEAM);
}
STATE_DISPLAY(48610420,"幕登场结算（方0）","bool")
STATE_DISPLAY(48610421,"幕登场结算（方1）","bool")
}
