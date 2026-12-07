#pragma once

/**
 * @file Ctx.hpp
 * @author Adrian Szczepanski
 * @date 07-12-2026
 */

#include <cstddef>
#include <cstdint>

extern "C"
{
    /**
     * @brief Switch the current context to a new context.
     * 
     * @param saveSp Pointer to the stack pointer of the current context to save.
     * @param loadSp Stack pointer of the context to load.
     */
    void NPOS_ctxSwitch(void** saveSp, void* loadSp);
}

/**
 * @brief Initialize a new context with the given stack, size, and entry point.
 * 
 * @param stack Pointer to the context stack buffer, must be aligned to 16 bytes (using alignas).
 * @param size Size of the context stack buffer in bytes.
 * @param entry Entry point function for the new context.
 * @return void* Pointer to the top of the stack.
 */
void* NPOS_ctxInit(uint32_t* stack, size_t size, void (*entry)());
