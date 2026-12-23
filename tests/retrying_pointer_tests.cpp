#include <cassert>
#include <cstdio>
#include <thread>
#include <vector>
#include <core/retrying_pointer.hpp>
int main() {
    memory::retrying_pointer<int> cache;
    int calls=0,value=42;
    assert(!cache.get(0,[&]()->int*{++calls;return nullptr;}));
    assert(!cache.get(999,[&]{++calls;return &value;}));
    assert(calls==1);
    assert(cache.get(1000,[&]{++calls;return &value;})==&value && calls==2);
    assert(cache.get(2000,[&]()->int*{assert(false);return nullptr;})==&value);
    cache.invalidate();
    assert(!cache.get(2000,[]()->int*{return nullptr;}));
    memory::retrying_pointer<int> concurrent;
    std::atomic<int> concurrent_calls{};
    std::vector<std::thread> threads;
    for(int i=0;i<8;++i) threads.emplace_back([&]{
        concurrent.get(0,[&]{++concurrent_calls;return &value;});
    });
    for(auto& thread:threads) thread.join();
    assert(concurrent_calls==1 && concurrent.pointer.load()==&value);
    std::puts("PASS: missing lookup, delayed retry, recovery, invalidation and concurrent initialization");
}
