#pragma once

/**
 * @file PsPorts.hpp
 * @author Adrian Szczepanski
 * @date 16-12-2026
 */

#ifdef NPOS_KERNEL_STATS

#include <libnpos/console/Program.hpp>

namespace npos::console::program
{
    // psp prints a snapshot of the ports of the active system bus (a port is a fiber): id, priority, state,
    // share of the CPU, number of runs and stack usage. Unlike ps it does not list fibers that are not ports.
    // Needs the kernel built with NPOS_KERNEL_STATS.
    class PsPorts : public Program
    {
    public:
        PsPorts();

        int start(etl::string_view args) override;
    };
}

#endif
