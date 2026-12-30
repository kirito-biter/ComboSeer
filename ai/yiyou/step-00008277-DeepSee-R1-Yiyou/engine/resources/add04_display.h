#pragma once
#include <plugin/plugin_interface.h>
#include <cstdio>

// 在插件侧解码，避免通用展示路径跨动态库读取 any 时返回问号。
namespace add04 {
inline bool decodeInt(const std::any& item,DecodedValue& out) {
    auto v=std::any_cast<int>(&item);
    if(!v)return false;
    std::snprintf(out.text,sizeof(out.text),"%d",*v);
    return true;
}
}
#define ADD04_DISPLAY_INT(key,label) \
    namespace { const bool display##key = ::plugin_reg::add_storage_display( \
        {key,label,"int",::add04::decodeInt}, \
        ::id_collision::source_of(__FILE__,__LINE__,"STATE_DISPLAY")); }
