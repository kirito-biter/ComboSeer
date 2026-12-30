#pragma once
// effect_des 230、231。跨插件只共享整型层数，不共享对象类型。
namespace dragon12 {
constexpr int hate=2141010, resentment=2141020;
inline int count(BattleContext* c,int key){
    auto it=c->plugin_storage.find(key);
    if(it!=c->plugin_storage.end())if(auto p=std::any_cast<int>(&it->second))return *p;
    return 0;
}
}
