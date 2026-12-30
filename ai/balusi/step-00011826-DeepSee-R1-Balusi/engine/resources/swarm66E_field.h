#pragma once
// effect_icon 1964、effect_info 1813。泳馆和舞台为互斥场地，二者都随蒂朵离场。
// 状态按实际登场轮记到期轮，战阶被中断时不发恢复，也不会延长场地。
namespace dido66 {
constexpr int pool=196401, stage=196402, expiry=196403, next=196404, duration=196405;
inline void clear(ElfPet& p) {
    remove_mark(p.marks,pool);
    remove_mark(p.marks,stage);
    p.on_stage_storage.erase(expiry);
}
inline void set(ElfPet& p,int field,int end) {
    clear(p);
    add_mark(p.marks,field,field==pool?"灵籁泳馆":"星璨舞台");
    p.on_stage_storage[expiry]=end;
}
}
