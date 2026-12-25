#include "finish.h"

#include "games.h"

namespace { void (*g_fn)(int level) = nullptr; }

extern "C" {   // for the hooks
void* g_completed_rest[2] = {};
void level_completed(int level) { g_fn(level); }
}

namespace {

// In the middle of a function of the game (tomb::Game::completed), after a call of its own: of the registers that a function may change,
// it still needs the three that are kept here.
#define COMPLETED(REST)                 \
    asm("pushq %rbp\n"                  \
        "movq %rsp, %rbp\n"             \
        "pushq %rcx\n"                  \
        "pushq %rdx\n"                  \
        "pushq %r8\n"                   \
        "leal 1(%rcx), %ecx\n"          \
        "subq $0x28, %rsp\n"            \
        "andq $-16, %rsp\n"             \
        "callq level_completed\n"       \
        "movq -24(%rbp), %r8\n"         \
        "movq -16(%rbp), %rdx\n"        \
        "movq -8(%rbp), %rcx\n"         \
        "movq %rbp, %rsp\n"             \
        "popq %rbp\n"                   \
        "jmpq *" REST "(%rip)\n")
__attribute__((naked)) void completed_first() { COMPLETED("g_completed_rest"); }
__attribute__((naked)) void completed_second() { COMPLETED("g_completed_rest+8"); }

}  // namespace

bool finish::init(void (*fn)(int level)) {
    g_fn = fn;
    const auto& places = tomb::now->completed;
    return tomb::hook(places[0], completed_first, &g_completed_rest[0]) && (!places[1].rva || tomb::hook(places[1], completed_second, &g_completed_rest[1]));
}
