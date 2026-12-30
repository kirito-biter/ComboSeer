#pragma once
// effect_des 601–604 与 177，技能和魂印同读在场状态。天机归队伍，龙胆跟精灵。
namespace swarm66 {
constexpr int insight=257702, change=257703, courage=20200177;
inline bool extreme(const ElfPet& p,int idx,bool high){
    if(idx<0 || idx>=5 || p.skills[idx].type==SkillType::Attribute)return false;
    for(const auto& sk:p.skills)
        if(sk.type!=SkillType::Attribute && (high?sk.pp>p.skills[idx].pp:sk.pp<p.skills[idx].pp))
            return false;
    return true;
}
inline bool transformed(BattleContext* c,int s){
    auto& p=c->getPet(s);
    return any_int_or(p.on_stage_storage[change],-1)>=c->roundCount &&
        extreme(p,c->roundChoice[s][1],true);
}
}
