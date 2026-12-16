#pragma once

/**
 * @file Ps.hpp
 * @author Adrian Szczepanski
 * @date 16-12-2026
 */

#ifdef NPOS_KERNEL_STATS

#include <libnpos/console/Program.hpp>

namespace npos::console::program
{
    // ps prints a snapshot of the fibers of the scheduler: priority, state, share of the CPU, number of runs and stack usage.
    // Needs the kernel built with NPOS_KERNEL_STATS.
    class Ps : public Program
    {
    public:
        // The scheduler has to outlive the program.
        Ps();

        int start(etl::string_view args) override;

    private:
    };
}

#endif
