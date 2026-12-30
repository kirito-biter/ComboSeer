#pragma once
namespace songs09 {
// 复用 k421 的唱词总数与分类。双侧回合戳以 100 为间距，避免下一键与上一键+1重合。
constexpr int total=4697000,kind=4697010,gain=1024560004;
inline int key(int base,int s){return base+100*s;}
inline int value(BattleContext* c,int k){
    auto i=c->plugin_storage.find(k);
    if(i==c->plugin_storage.end())return 0;
    auto p=std::any_cast<int>(&i->second);
    return p?*p:0;
}
inline void add(BattleContext* c,int s,int i){
    int n=value(c,total+s);
    if(n>=4 || i<0 || i>3)return;
    c->plugin_storage[total+s]=n+1;
    int k=kind+10*s+i;
    c->plugin_storage[k]=value(c,k)+1;
    c->plugin_storage[key(gain,s)]=c->roundCount;
}
struct Runtime {
    int round=-1,verse=-1,bonus=0;
    bool wired=false;
};
inline Runtime& runtime09(BattleContext* c,int s){
    auto& v=c->getPet(s).on_stage_storage[245609];
    if(!v.has_value())v=Runtime{};
    return std::any_cast<Runtime&>(v);
}
}
