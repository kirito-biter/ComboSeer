#pragma once
#include <algorithm>
#include <any>
#include <array>
#include <entities/elf-pet.h>

// 只给小窗逐招公开的对手记账。真实四招的己方和完整对战没有这份记录。
// 随宠保留，受击、回合结算与合法性仍使用技能本身的 PP。
namespace xuan_public_pp {
constexpr int xuanPublicPpKey=2553;
struct Slot { int id=0,upper=0,last=0; };
using Book=std::array<Slot,5>;
inline void reveal(ElfPet& p,int i){
    auto& value=p.soulmark_storage[xuanPublicPpKey];
    if(!value.has_value())value=Book{};
    const auto& h=p.skills[i];
    std::any_cast<Book&>(value)[i]={h.id,h.maxPP,h.pp};
}
inline void cleared(ElfPet& p,int i){
    auto it=p.soulmark_storage.find(xuanPublicPpKey);
    if(it==p.soulmark_storage.end()||i<0||i>=5||p.skills[i].pp!=0)return;
    auto& a=std::any_cast<Book&>(it->second)[i];
    if(a.id==p.skills[i].id)a.upper=a.last=0;
}
// 只减去确实出招时消耗的基础次数。观察到 PP 回升时加回。
// 扣最低、随机扣点和普通校正导致的减少均不足以证明这个槽耗尽。
inline void observe(ElfPet& p,int used=-1){
    auto it=p.soulmark_storage.find(xuanPublicPpKey);
    if(it==p.soulmark_storage.end())return;
    auto& book=std::any_cast<Book&>(it->second);
    for(int i=0;i<5;++i){
        const auto& h=p.skills[i];
        if(h.id<=0||h.pp<0)continue;
        auto& a=book[i];
        if(a.id!=h.id){reveal(p,i);continue;}
        if(h.pp>a.last)a.upper=std::min(h.maxPP,a.upper+(h.pp-a.last));
        else if(i==used&&h.pp<a.last&&a.upper>0)--a.upper;
        a.upper=std::max(a.upper,h.pp);
        a.last=h.pp;
    }
}
inline bool certain(const ElfPet& p){
    auto it=p.soulmark_storage.find(xuanPublicPpKey);
    if(it==p.soulmark_storage.end())return true;
    const auto& book=std::any_cast<const Book&>(it->second);
    bool complete=true;
    for(int i=0;i<5;++i){
        const auto& h=p.skills[i];
        if(h.id<=0){complete=false;continue;}
        if(h.pp==0&&book[i].id==h.id&&book[i].upper==0)return true;
    }
    return complete;
}
}
