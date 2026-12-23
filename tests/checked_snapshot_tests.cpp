#include <cassert>
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <cstdio>
#include <core/checked_snapshot.hpp>

struct Reader {
    std::unordered_map<std::uintptr_t,std::uint64_t>* fields{};
    int* calls{};
    template<typename T> std::optional<T> operator()(std::uintptr_t address) const {
        ++*calls;
        const auto it=fields->find(address);
        if(it==fields->end()) return std::nullopt;
        return static_cast<T>(it->second);
    }
};
int main() {
    assert(!memory::readable_user_range(0,8));
    assert(!memory::readable_user_range(0xCCCCCCCCCCC3C0ABULL,8));
    assert(!memory::readable_user_range(UINT64_MAX,8));
    assert(!memory::readable_user_range(0x7ffffffffffeULL,8));
    assert(memory::readable_user_range(0x10000,8));
    std::unordered_map<std::uintptr_t,std::uint64_t> fields{{0x10000,0x20000},{0x20000,42}};
    int calls=0;
    memory::checked_snapshot<Reader> ok{{&fields,&calls}};
    auto next=ok.read<std::uintptr_t>(0x10000);
    assert(ok.read<std::uint64_t>(next)==42 && ok.valid && calls==2);
    fields[0x10000]=0xCCCCCCCCCCC3C033ULL;
    calls=0;
    memory::checked_snapshot<Reader> poison{{&fields,&calls}};
    next=poison.read<std::uintptr_t>(0x10000);
    assert(poison.read<std::uintptr_t>(next+0x78)==0 && !poison.valid && calls==1);
    assert(poison.read<std::uintptr_t>(0x20000)==0 && calls==1);
    calls=0;
    memory::checked_snapshot<Reader> freed{{&fields,&calls}};
    fields[0x10000]=0x20000;
    next=freed.read<std::uintptr_t>(0x10000);
    fields.erase(0x20000);
    assert(freed.read<std::uintptr_t>(next)==0 && !freed.valid && calls==2);
    assert(freed.read<std::uintptr_t>(0x10000)==0 && calls==2);
    std::puts("PASS: valid chain, captured poison pointer, failed read, and invalidation");
}
