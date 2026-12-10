#include "Fiber.hpp"


using namespace npos::kernel;
using namespace npos::kernel::nps;

Fiber::Fiber(etl::string_view name, etl::span<uint32_t> stack, Entry entry, void* arg, Priority priority)
    : name(name)
    , stack(stack)
    , entry(entry)
    , argument(arg)
    , priority(priority)
    , finished(false)
{
    for(size_t i = 0; i < stack.size(); ++i)
            stack[i] = i < Fiber::GUARD_WORDS ? Fiber::STACK_GUARD : Fiber::STACK_FILL;
}

size_t Fiber::getStackSize() const 
{ 
    return stack.size() - GUARD_WORDS; 
}

size_t Fiber::getStackUsed() const
{
    size_t untouched = 0;

    for(size_t i = GUARD_WORDS; i < stack.size() and stack[i] == STACK_FILL; ++i)
        ++untouched;

    return getStackSize() - untouched;
}

bool Fiber::isStackOverflowed() const
{
    for(size_t i = 0; i < GUARD_WORDS; ++i)
    {
        if(stack.data()[i] != STACK_GUARD)
            return true;
    }

    return false;
}