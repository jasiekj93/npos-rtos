#include "Fiber.hpp"


using namespace npos::kernel;
using namespace npos::kernel::nps;

Fiber::Fiber(etl::string_view name, etl::span<uint32_t> stack, Entry entry, void* arg, Priority priority)
    : name(name)
    , stack(stack)
    , entry(entry)
    , argument(arg)
    , priority(priority)
{
}

size_t Fiber::getStackSize() const 
{ 
    return stack.size() - GUARD_WORDS; 
}

// Ile słów stosu fiber kiedykolwiek użył (od startu), łącznie z ramką startową.
size_t Fiber::getStackUsed() const
{
    size_t untouched = 0;

    for(size_t i = GUARD_WORDS; i < stack.size() and stack[i] == STACK_FILL; ++i)
        ++untouched;

    return getStackSize() - untouched;
}

// Czy strażnik na dnie stosu został zamazany, czyli stos się przepełnił.
bool Fiber::isStackOverflowed() const
{
    for(size_t i = 0; i < GUARD_WORDS; ++i)
    {
        if(stack.data()[i] != STACK_GUARD)
            return true;
    }

    return false;
}