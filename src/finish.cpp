#include "finish.h"

#include "games.h"

namespace { void (*g_fn)(int level) = nullptr; }

extern "C" {   // for the hooks
void* g_completed_rest[2] = {};
int32_t g_completed_add[2] = {1, 1};              // what makes the level, counted from 1, of what is in rcx there
void level_completed(int level) { g_fn(level); }
}

namespace {

// In the middle of a function of the game (tomb::Game::completed), after a call of its own: of the registers that a function may change,
// it still needs some (rcx, rdx, in Steam's r8): all those that hold whole numbers are kept here, but for rax.
#define COMPLETED(REST, ADD)            \
    asm("pushq %rbp\n"                  \
        "movq %rsp, %rbp\n"             \
        "pushq %rcx\n"                  \
        "pushq %rdx\n"                  \
        "pushq %r8\n"                   \
        "pushq %r9\n"                   \
        "pushq %r10\n"                  \
        "pushq %r11\n"                  \
        "addl " ADD "(%rip), %ecx\n"    \
        "subq $0x28, %rsp\n"            \
        "andq $-16, %rsp\n"             \
        "callq level_completed\n"       \
        "movq -48(%rbp), %r11\n"        \
        "movq -40(%rbp), %r10\n"        \
        "movq -32(%rbp), %r9\n"         \
        "movq -24(%rbp), %r8\n"         \
        "movq -16(%rbp), %rdx\n"        \
        "movq -8(%rbp), %rcx\n"         \
        "movq %rbp, %rsp\n"             \
        "popq %rbp\n"                   \
        "jmpq *" REST "(%rip)\n")
__attribute__((naked)) void completed_first() { COMPLETED("g_completed_rest", "g_completed_add"); }
__attribute__((naked)) void completed_second() { COMPLETED("g_completed_rest+8", "g_completed_add+4"); }

}  // namespace

bool finish::init(void (*fn)(int level)) {
    g_fn = fn;
    const auto& places = tomb::now->completed;
    for (int i = 0; i < 2; ++i) g_completed_add[i] = 1 - tomb::now->completed_from[i];
    return tomb::hook(places[0], completed_first, &g_completed_rest[0]) && (!places[1].rva || tomb::hook(places[1], completed_second, &g_completed_rest[1]));
}
