#pragma once
// effect_des 531/532 每战只有一对，镜像时也共享。
namespace moon13 {
constexpr int blood=531,cold=532;
constexpr int base=41470000;
inline int get(BattleContext* c,int key){
    auto it=c->plugin_storage.find(base+key);
    return it==c->plugin_storage.end()?0:any_int_or(it->second);
}
inline void set(BattleContext* c,int key,int value){c->plugin_storage[base+key]=value;}
inline bool held(BattleContext* c,int side,int moon){return get(c,moon)==side+1;}
constexpr int stopped=1,next=2;
}
