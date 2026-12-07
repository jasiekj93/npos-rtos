#include <libnpos/kernel/nps/Ctx.hpp>

// Układ stosu od najniższego adresu (tak, jak go zdejmuje ctx_switch):
//
//   sp -> [s16..s31: 16 słów][r4..r11: 8 słów][pc = entry | 1]  <- top (wyrównany do 8)
//
// Bit 0 adresu musi być ustawiony: na Cortex-M wszystko jest w trybie Thumb,
// a skok pod adres z bitem 0 równym 0 kończy się HardFaultem.
void* NPOS_ctxInit(uint32_t* stack, size_t words, void (*entry)())
{
    auto top = reinterpret_cast<uint32_t*>(reinterpret_cast<uintptr_t>(stack + words) & ~uintptr_t{7});

    constexpr int FRAME_WORDS = 16 + 8 + 1;
    top -= FRAME_WORDS;

    for(int i = 0; i < FRAME_WORDS - 1; ++i)
        top[i] = 0;

    top[FRAME_WORDS - 1] = reinterpret_cast<uint32_t>(entry) | 1u;

    return top;
}
