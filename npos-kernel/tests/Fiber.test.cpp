#include <libnpos/kernel/nps/Fiber.hpp>

#include <CppUTest/TestHarness.h>

using namespace npos::kernel::nps;

namespace
{
    // Opens the protected constants and the state.
    class TestFiber : public Fiber
    {
    public:
        using Fiber::Fiber;
        using Fiber::GUARD_WORDS;
        using Fiber::STACK_FILL;
        using Fiber::STACK_GUARD;
    };

    void noEntry(void*)
    {
    }

    constexpr size_t STACK_WORDS = 64;
}

TEST_GROUP(Fiber)
{
    alignas(16) uint32_t stack[STACK_WORDS];
    TestFiber fiber{"fiber", etl::span<uint32_t>(stack), noEntry, nullptr, 3};
};

TEST(Fiber, KeepsNameAndPriority)
{
    CHECK(fiber.getName() == etl::string_view("fiber"));
    CHECK_EQUAL(3, fiber.getPriority());
}

TEST(Fiber, FillsTheStackWithAGuardAtTheBottom)
{
    for(size_t i = 0; i < TestFiber::GUARD_WORDS; ++i)
        CHECK_EQUAL(TestFiber::STACK_GUARD, stack[i]);

    for(size_t i = TestFiber::GUARD_WORDS; i < STACK_WORDS; ++i)
        CHECK_EQUAL(TestFiber::STACK_FILL, stack[i]);
}

TEST(Fiber, DoesNotCountTheGuardInTheStackSize)
{
    CHECK_EQUAL(STACK_WORDS - TestFiber::GUARD_WORDS, fiber.getStackSize());
    CHECK_EQUAL(0, fiber.getStackUsed());
    CHECK_EQUAL(fiber.getStackSize(), fiber.getStackFree());
}

TEST(Fiber, CountsTheStackUsedFromTheTopDownToTheLastTouchedWord)
{
    stack[STACK_WORDS - 1] = 0;
    CHECK_EQUAL(1, fiber.getStackUsed());

    stack[TestFiber::GUARD_WORDS + 10] = 0;
    CHECK_EQUAL(STACK_WORDS - TestFiber::GUARD_WORDS - 10, fiber.getStackUsed());
    CHECK_EQUAL(10, fiber.getStackFree());
}

TEST(Fiber, DetectsAStackOverflowWhenAnyGuardWordChanges)
{
    CHECK(not fiber.isStackOverflowed());

    stack[TestFiber::GUARD_WORDS - 1] = 0;

    CHECK(fiber.isStackOverflowed());
}
