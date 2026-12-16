/**
 * @file Main.cpp
 * @author Adrian Szczepanski
 * @date 2026-12-10
 */

#include <chrono>

#include <libnpos/kernel/nps/Scheduler.hpp>
#include <libnpos/kernel/ipc/SystemBus.hpp>

#include <libnpos/sys/lookup/Lookup.hpp>

#include <libnpos/littlefs/Port.hpp>

#include <libnpos/driver/Port.hpp>
#include <libnpos/driver/handler/UartInterrupt.hpp>
#include <libnpos/driver/handler/RtcClock.hpp>
#include <libnpos/driver/handler/HashProcessor.hpp>

#include <libnpos/console/LogPort.hpp>
#include <libnpos/console/Terminal.hpp>
#include <libnpos/console/Port.hpp>

#include <libnpos/console/program/Cat.hpp>
#include <libnpos/console/program/Cd.hpp>
#include <libnpos/console/program/Date.hpp>
#include <libnpos/console/program/Echo.hpp>
#include <libnpos/console/program/Hexdump.hpp>
#include <libnpos/console/program/Ls.hpp>
#include <libnpos/console/program/Mkdir.hpp>
#include <libnpos/console/program/Pwd.hpp>
#include <libnpos/console/program/Ps.hpp>
#include <libnpos/console/program/PsPorts.hpp>
#include <libnpos/console/program/Random.hpp>
#include <libnpos/console/program/Rmdir.hpp>
#include <libnpos/console/program/Touch.hpp>

#include <libnpos/mdlwr/program/Cp.hpp>
#include <libnpos/mdlwr/program/Mv.hpp>
#include <libnpos/mdlwr/program/Rm.hpp>
#include <libnpos/mdlwr/program/Sha256sum.hpp>

#include <libnpos/driver/emulator/ICache.hpp>
#include <libnpos/driver/emulator/Flash.hpp>
#include <libnpos/driver/emulator/Rtc.hpp>
#include <libnpos/driver/emulator/ConsoleUart.hpp>
#include <libnpos/driver/emulator/Hash.hpp>

static uint64_t getUnixTimeMs()
{
    using namespace std::chrono;

    return duration_cast<milliseconds>(
        system_clock::now().time_since_epoch()
    ).count();
}

class SystemTickSource : public npos::kernel::TickSource
{
public:
    SystemTickSource() 
        : start(getUnixTimeMs()) 
    {
    }

    npos::kernel::Tick getTick() override { return static_cast<npos::kernel::Tick>(getUnixTimeMs() - start); }

protected:
    

private:
    uint64_t start;
};

// Waits for the next millisecond, so one call of the idle function takes up to 1 ms.
static void idleFunction()
{
    auto start = getUnixTimeMs();

    while(start == getUnixTimeMs())
        ;

    return;
}

int main()
{
    SystemTickSource systemTickSource;
    npos::driver::emulator::Flash flash;
    npos::driver::emulator::ICache cache;
    npos::driver::emulator::Rtc rtc;
    npos::driver::emulator::ConsoleUart consoleUart;
    npos::driver::emulator::Hash hash;

    npos::kernel::nps::SchedulerStatic<5> scheduler(systemTickSource);
    scheduler.setIdleFunction(npos::kernel::nps::Scheduler::IdleFunction(idleFunction));
    npos::kernel::ipc::SystemBusStatic<5> systemBus;


    npos::sys::lookup::LookupStatic<1024, 10, 10> lookup;
    scheduler.add(lookup);
    systemBus.add(lookup);

    npos::littlefs::PortStatic<1024, 10, 10, 10> filesystem("fs", flash, &cache, "/", 5);
    scheduler.add(filesystem);
    systemBus.add(filesystem);

    npos::driver::PortStatic<1024, 10, 10> driverPort("driver", 10);
    scheduler.add(driverPort);
    systemBus.add(driverPort);

    npos::driver::handler::UartInterrupt uartInterrupt("/dev/tty0", consoleUart);
    driverPort.add(uartInterrupt);
    npos::driver::handler::RtcClock rtcClock("/dev/rtc", rtc);
    driverPort.add(rtcClock);
    npos::driver::handler::HashProcessor hashProcessor("/dev/hash", hash);
    driverPort.add(hashProcessor);

    npos::console::PortStatic<1024, 10, 20> consolePort("term" , "/dev/tty0", 2);
    scheduler.add(consolePort);
    systemBus.add(consolePort);

    npos::console::LogPortStatic<1024, 50> logPort(consolePort.getTerminal(), 1);
    scheduler.add(logPort);
    systemBus.add(logPort);

    auto& terminal = consolePort.getTerminal();

    npos::console::program::Cat catProgram;
    npos::console::program::Cd cdProgram;
    npos::console::program::Date dateProgram("/dev/rtc");
    npos::console::program::Echo echoProgram;
    npos::console::program::Hexdump hexdumpProgram;
    npos::console::program::Ls lsProgram;
    npos::console::program::Mkdir mkdirProgram;
    npos::console::program::Pwd pwdProgram;
#ifdef NPOS_KERNEL_STATS
    npos::console::program::Ps psProgram;
    npos::console::program::PsPorts pspProgram;
#endif
    npos::console::program::Random randomProgram;
    npos::console::program::Rmdir rmdirProgram;
    npos::console::program::Touch touchProgram;

    npos::mdlwr::program::Cp cpProgram;
    npos::mdlwr::program::Mv mvProgram;
    npos::mdlwr::program::Rm rmProgram;
    npos::mdlwr::program::Sha256sum sha256sumProgram("/dev/hash");

    terminal.addProgram(catProgram);
    terminal.addProgram(cdProgram);
    terminal.addProgram(dateProgram);
    terminal.addProgram(echoProgram);
    terminal.addProgram(hexdumpProgram);
    terminal.addProgram(lsProgram);
    terminal.addProgram(mkdirProgram);
    terminal.addProgram(pwdProgram);
#ifdef NPOS_KERNEL_STATS
    terminal.addProgram(psProgram);
    terminal.addProgram(pspProgram);
#endif
    terminal.addProgram(randomProgram);
    terminal.addProgram(rmdirProgram);
    terminal.addProgram(touchProgram);

    terminal.addProgram(cpProgram);
    terminal.addProgram(mvProgram);
    terminal.addProgram(rmProgram);
    terminal.addProgram(sha256sumProgram);

    scheduler.run();
}