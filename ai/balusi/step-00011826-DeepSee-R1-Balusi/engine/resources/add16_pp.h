#pragma once
namespace bell16 {
inline int deficit(BattleContext* c){
    int sum=0;
    for(int s:{0,1}) for(auto& sk:c->getPet(s).skills)
        if(sk.id>0&&sk.pp>=0)sum+=std::max(0,sk.maxPP-sk.pp);
    return sum;
}
}
