#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include "../cs2/velocity-cs2/project/utilities/bhop_policy.hpp"
#include "../cs2/velocity-cs2/project/utilities/input_policy.hpp"

struct Bits {
    unsigned value{};
    void clear(unsigned mask) { value &= ~mask; }
};
struct Step {
    Bits m_has_bits;
    std::uint64_t m_button{};
    bool m_pressed{};
    float time{}, m_analog_forward_delta{}, m_analog_left_delta{}, m_pitch_delta{}, m_yaw_delta{};
    std::uint64_t button() const { return m_button; }
    void set_button(std::uint64_t v) { m_button=v; m_has_bits.value|=1; }
    void clear_button() { m_button=0; m_has_bits.clear(1); }
    void clear_pressed() { m_pressed=false; m_has_bits.clear(2); }
    float when() const { return time; }
};
struct Base {
    std::array<Step,8> steps{};
    int count{};
    Base* mutable_base() { return this; }
    bool has_base() const { return true; }
    int subtick_moves_size() const { return count; }
    Step* mutable_subtick_moves(int i) { return &steps.at(i); }
};
struct Command {
    Base csgo_user_cmd;
    struct { std::uint64_t value{},value_changed{},value_scroll{}; } buttons;
};
#ifdef BHOP_REFERENCE_AVAILABLE
struct Reference {
    Base pb;
    struct { std::uint64_t m_button_state{},m_button_state2{},m_button_state3{}; } m_button_state;
};
#endif

int main() {
    int misses = 0;
    for (std::uint32_t command = 1; command <= 10000; ++command) {
        const auto first = bhop_policy::skip_legit_landing(command);
        assert(first == bhop_policy::skip_legit_landing(command));
        misses += first ? 1 : 0;
    }
    assert(misses >= 1300 && misses <= 1700);
    constexpr std::uint64_t high = 1ull<<40;
    unsigned cases=0;
    for (unsigned a=0;a<16;++a) for(unsigned b=0;b<16;++b) for(unsigned c=0;c<16;++c)
    for(bool ground:{false,true}) for(bool held:{false,true}) {
        Command cmd{};
        cmd.buttons={a|high,b|high,c|high};
        auto& base=cmd.csgo_user_cmd;
        base.count=5;
        base.steps[0]={{7},2,true,0.2f};
        base.steps[1]={{7},3,true,0.3f};
        base.steps[2]={{7},1,true,0.4f};
        base.steps[3]={{0x18},0,false,0.5f,0.25f,-0.5f};
        base.steps[4]={{0x47},2,false,0.6f,0,0,0,12};
        const auto before=cmd;
#ifdef BHOP_REFERENCE_AVAILABLE
        Reference ref{};
        ref.pb=base;
        ref.m_button_state={a|high,b|high,c|high};
        const bool expected=command_movement::bunnyhop(ref,ground,held);
#endif
        const bool changed=bhop_policy::apply(cmd,ground,held);
        assert((cmd.buttons.value&~2ull)==(before.buttons.value&~2ull));
        assert((cmd.buttons.value_changed&~2ull)==(before.buttons.value_changed&~2ull));
        assert((cmd.buttons.value_scroll&~2ull)==(before.buttons.value_scroll&~2ull));
        if(ground) assert(cmd.buttons.value_scroll==before.buttons.value_scroll);
        else assert(!(cmd.buttons.value&2) && !(cmd.buttons.value_changed&2) && !(cmd.buttons.value_scroll&2));
        assert(base.count==before.csgo_user_cmd.count);
        for(int i=0;i<base.count;++i) {
            const auto& s=base.steps[i];
            const auto& old=before.csgo_user_cmd.steps[i];
            assert(s.time==old.time && s.m_analog_forward_delta==old.m_analog_forward_delta &&
                   s.m_analog_left_delta==old.m_analog_left_delta && s.m_yaw_delta==old.m_yaw_delta);
#ifdef BHOP_REFERENCE_AVAILABLE
            const auto& r=ref.pb.steps[i];
            assert(s.m_button==r.m_button && s.m_pressed==r.m_pressed && s.m_has_bits.value==r.m_has_bits.value);
#endif
        }
#ifdef BHOP_REFERENCE_AVAILABLE
        assert(changed==expected);
        assert(cmd.buttons.value==ref.m_button_state.m_button_state &&
               cmd.buttons.value_changed==ref.m_button_state.m_button_state2 &&
               cmd.buttons.value_scroll==ref.m_button_state.m_button_state3);
#else
        (void)changed;
#endif
        ++cases;
    }
    // Keep native jump transitions in chronological order through input reset.
    struct List {
        struct Rep { int allocated_size{8}; std::array<Step*,8> elements{}; } rep;
        Rep* m_rep=&rep;
        int m_current_size{},m_total_size{8};
        int size()const{return m_current_size;}
        Step* mutable_at(int i){return rep.elements.at(i);}
    } list;
    std::array<Step,8> payload{};
    for(int i=0;i<8;++i) list.rep.elements[i]=&payload[i];
    list.m_current_size=4;
    payload[0]={{7},1,true,0.1f};
    payload[1]={{0x7f},3,true,0.2f,1,1,1,1};
    payload[2]={{7},2,false,0.7f};
    payload[3]={{7},4,true,0.8f};
    assert(bhop_policy::retain_jump_events(list));
    assert(list.size()==2 && list.mutable_at(0)==&payload[1] && list.mutable_at(1)==&payload[2]);
    assert(payload[1].m_button==2 && payload[1].m_pressed && payload[1].time==0.2f);
    assert(payload[1].m_analog_forward_delta==0 && payload[1].m_yaw_delta==0 && payload[1].m_has_bits.value==7);
    assert(!payload[2].m_pressed && payload[2].time==0.7f);
    for(int i=0;i<8;++i) for(int j=i+1;j<8;++j) assert(list.rep.elements[i]!=list.rep.elements[j]);
    list.m_current_size=4;
    list.rep.elements[0]=&payload[0]; list.rep.elements[1]=&payload[1];
    list.rep.elements[2]=&payload[2]; list.rep.elements[3]=&payload[3];
    payload[0].time=0.8f; payload[1].time=0.2f; payload[2].time=0.f; payload[3].time=0.2f;
    assert(input_policy::sort_steps(list));
    assert(list.mutable_at(0)==&payload[2] && list.mutable_at(1)==&payload[1] &&
           list.mutable_at(2)==&payload[3] && list.mutable_at(3)==&payload[0]);
    assert(payload[0].time==0.8f && payload[1].m_pressed && !payload[2].m_pressed);
    payload[0].time=1.f;
    const auto pointers=list.rep.elements;
    assert(!input_policy::sort_steps(list) && list.rep.elements==pointers);
    list.m_current_size=9;
    assert(!bhop_policy::retain_jump_events(list) && list.m_current_size==9);
    std::printf("PASS: %u button scenarios, input retention and data preservation",cases);
#ifdef BHOP_REFERENCE_AVAILABLE
    std::puts("; matched the supplied Darkside implementation");
#else
    std::puts("");
#endif
}
