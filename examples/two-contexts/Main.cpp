/**
 * @file Main.cpp
 * @author Adrian Szczepanski
 * @date 2026-12-07
 */


#include <cstdio>

#include <libnpos/kernel/nps/Ctx.hpp>

alignas(16) static uint32_t stackA[1024];   // 4 KB stosu dla A
alignas(16) static uint32_t stackB[1024];   // 4 KB stosu dla B

static void* mainSp;    // tu ctx_switch zapisze sp maina, gdy przełączamy się na A
static void* aSp;       // tu ctx_switch zapisze sp A, gdy A odda sterowanie
static void* bSp;

static void taskA()
{
    int counter = 100;      // zmienna lokalna leży na stosie A

    for(int i = 0; i < 3; ++i)
    {
        std::printf("  [A] counter = %d, oddaję sterowanie\n", counter);
        ++counter;
        NPOS_ctxSwitch(&aSp, bSp);   // przełączamy się na B
        std::printf("  [A] wróciłem, counter = %d\n", counter);
    }

    NPOS_ctxSwitch(&aSp, mainSp);   // po zakończeniu pętli wracamy do maina
}

static void taskB()
{
    int counter = 0;      // zmienna lokalna leży na stosie B

    for(;;)
    {
        std::printf("  [B] counter = %d, oddaję sterowanie\n", counter);
        ++counter;
        NPOS_ctxSwitch(&bSp, aSp);   // wracamy do A; zwrócimy tu dopiero przy następnym przełączeniu na B
        std::printf("  [B] wróciłem, counter = %d\n", counter);
    }
}

int main()
{
    aSp = NPOS_ctxInit(stackA, 1024, taskA);
    bSp = NPOS_ctxInit(stackB, 1024, taskB);

    std::printf("[main] przełączam na A\n");
    NPOS_ctxSwitch(&mainSp, aSp);
    std::printf("[main] A oddał sterowanie\n");
}
