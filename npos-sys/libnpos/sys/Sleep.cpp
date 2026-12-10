// #include "Sleep.hpp"

// #include <libnpos/kernel/nps/Scheduler.hpp>

// namespace npos::sys
// {
//     void sleep(kernel::Tick ticks)
//     {
//         Fiber* self = active_->current_;
//         self->wakeAt_ = active_->now_ + ticks;
//         self->state_ = Fiber::State::SLEEPING;
//         yield();
//     }
// }