#include <libnpos/kernel/nps/Ctx.hpp>

static_assert(sizeof(void*) == 4, "port x86 jest 32-bitowy: buduj z -m32");

// Układ stosu od najniższego adresu (tak, jak go zdejmuje ctx_switch):
//
//   sp -> [edi][esi][ebx][ebp][entry][fałszywy adres powrotu]  <- top (wyrównany do 16)
//
// `ret` zdejmuje `entry` i skacze tam. W chwili wejścia do entry() esp wskazuje na
// fałszywy adres powrotu, a esp+4 == top jest wyrównany do 16, tak jak wymaga ABI.
void* NPOS_ctxInit(uint32_t* stack, size_t words, void (*entry)())
{
    auto top = reinterpret_cast<uint32_t*>(reinterpret_cast<uintptr_t>(stack + words) & ~uintptr_t{15});

    top[-1] = 0;                                        // entry() nie może wrócić
    top[-2] = reinterpret_cast<uint32_t>(entry);
    for(int i = 3; i <= 6; ++i)
        top[-i] = 0;                                    // ebp, ebx, esi, edi

    return top - 6;
}
