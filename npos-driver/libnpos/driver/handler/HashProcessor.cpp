#include "HashProcessor.hpp"

#include <libnpos/driver/Wfi.hpp>

using namespace npos;
using namespace npos::driver;
using namespace npos::driver::handler;

HashProcessor::HashProcessor(etl::string_view name, hal::Hash& hash)
    : Handler(name)
    , hash(hash)
{
}

bool HashProcessor::accepts(kernel::ipc::Message::Type type) const
{
    return (type == sys::dev::msg::Type::HASH_PROCESS);
}

void HashProcessor::process(kernel::ipc::Message& message)
{
    auto& request = static_cast<sys::dev::msg::Hash&>(message);

    if(request.getOperation() == sys::dev::msg::Hash::Operation::ACCUMULATE)
    {
        bool finished = false;

        Interrupt result;
        hash.setInterruptHandler(&result);

        if(not hash.accumulateIt(request.getInput(), finished))
        {
            hash.clearInterruptHandler();
            request.setStatus(sys::dev::Status::DEVICE_ERROR);
            return;
        }

        if(not finished)
        {
            kernel::nps::Scheduler::waitForEvent(result.handled);
            hash.clearInterruptHandler();
            onInterrupt(result, request);
        }
        else
        {
            hash.clearInterruptHandler();
            request.setStatus(sys::dev::Status::SUCCESS);
        }
    }
    else if(request.getOperation() == sys::dev::msg::Hash::Operation::ACCUMULATE_END)
    {
        if(request.getOutput().size() != hal::Hash::DIGEST_SIZE)
            return void(request.setStatus(sys::dev::Status::INVALID_PARAMETER));

        auto result = waitForInterrupt(hash, [&request, this] { return hash.accumulateEndIt(request.getInput(), request.getOutput()); });

        if(not result)
            return void(request.setStatus(sys::dev::Status::DEVICE_ERROR));
        else
            return onInterrupt(*result, request);
    }
    else if(request.getOperation() == sys::dev::msg::Hash::Operation::COMPUTE)
    {
        if(request.getOutput().size() != hal::Hash::DIGEST_SIZE)
            return void(request.setStatus(sys::dev::Status::INVALID_PARAMETER));

        auto result = waitForInterrupt(hash, [&request, this] { return hash.startIt(request.getInput(), request.getOutput()); });

        if(not result)
            return void(request.setStatus(sys::dev::Status::DEVICE_ERROR));
        else
            return onInterrupt(*result, request);
    }
    else
        request.setStatus(sys::dev::Status::INVALID_OPERATION);
}

bool HashProcessor::initialize()
{
    return hash.init();
}

void HashProcessor::deinitialize()
{
    hash.deinit();
}

void HashProcessor::onInterrupt(Interrupt& interrupt, sys::dev::msg::Hash& request)
{
    switch (interrupt.code)
    {
    case hal::Hash::Event::INPUT_COMPLETE:
    {
        if(request.getOperation() != sys::dev::msg::Hash::Operation::ACCUMULATE)
            return;

        return void(request.setStatus(sys::dev::Status::SUCCESS));
    }
    case hal::Hash::Event::DIGEST_COMPLETE:
    {
        if(request.getOperation() == sys::dev::msg::Hash::Operation::ACCUMULATE)
            return;

        return void(request.setStatus(sys::dev::Status::SUCCESS));
    }
    case hal::Hash::Event::ERROR:
    {
        return void(request.setStatus(sys::dev::Status::DEVICE_ERROR));
    }
    default:
        break;
    }
}

