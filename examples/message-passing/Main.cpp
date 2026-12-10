/**
 * @file Main.cpp
 * @author Adrian Szczepanski
 * @date 2026-12-10
 */

#include <cstdio>

#include <libnpos/kernel/nps/Scheduler.hpp>
#include <libnpos/kernel/ipc/Port.hpp>
#include <libnpos/kernel/ipc/SystemBus.hpp>

using namespace npos::kernel;

class FakeTickSource : public TickSource
{
public:
    Tick getTick() override { current++; return current - 1; }

    static Tick now() { return current; }

    inline static Tick current = 0;
};


struct WorkerMessage : public ipc::Message
{
    static constexpr ipc::Message::Type TYPE = 0x1234;

    enum Status : ipc::Message::Status
    {
        SUCCESS = 0,
        FAILURE = 1
    };

    WorkerMessage(etl::string_view text)
    {
        this->type = TYPE;
        this->input.data = reinterpret_cast<const uint8_t*>(text.data());
        this->input.size = text.size();
    }

    inline etl::string_view getText() const
    {
        return etl::string_view(reinterpret_cast<const char*>(this->input.data), this->input.size);
    }

    inline Status getStatus() const
    {
        return static_cast<Status>(this->output.status);
    }

    inline WorkerMessage* setStatus(Status status)
    {
        this->output.status = status;
        return this;
    }
};

struct DriverMessage : public ipc::Message
{
    static constexpr ipc::Message::Type TYPE = 0x1235;

    enum Status : ipc::Message::Status
    {
        SUCCESS = 0,
        FAILURE = 1
    };

    DriverMessage(etl::string_view text)
    {
        this->type = TYPE;
        this->input.data = reinterpret_cast<const uint8_t*>(text.data());
        this->input.size = text.size();
    }

    inline etl::string_view getText() const
    {
        return etl::string_view(reinterpret_cast<const char*>(this->input.data), this->input.size);
    }

    inline Status getStatus() const
    {
        return static_cast<Status>(this->output.status);
    }

    inline DriverMessage* setStatus(Status status)
    {
        this->output.status = status;
        return this;
    }
};

class Client : public ipc::PortStatic<1024, 0>
{
public:
    Client() : ipc::PortStatic<1024, 0>("client", 3) {}

    void process() override
    {
        for(auto i = 0; i < 3; i++)
        {
            std::printf("Client: Sending message %d\r\n", i);
            WorkerMessage message("Hello");
            send(message, recipient);

            if(message.getStatus() == WorkerMessage::SUCCESS)
                std::printf("Client: Message %d sent successfully\r\n", i);
            else
                std::printf("Client: Message %d failed\r\n", i);
        }

        std::printf("Client: Sending unsupported message to Server\r\n");
        DriverMessage message("World");
        send(message, recipient);

        std::printf("Client: All messages sent\r\n");
    }

    inline void setRecipient(ipc::PortId recipient)
    {
        this->recipient = recipient;
    }

private:
    ipc::PortId recipient;
};

class Server : public ipc::PortStatic<1024, 10>
{
public:
    Server() : ipc::PortStatic<1024, 10>("server", 2) {}

    void process() override
    {
        for(auto i = 0; i < 4; i++)
        {
            ipc::Message* message;
            receive(&message);

            if(message->type != WorkerMessage::TYPE)
            {
                std::printf("Server: Received unsupported message type!\r\n");
                message->output.status = ipc::Message::MESSAGE_NOT_SUPPORTED;
                respond(message);
                continue;
            }

            auto* request = static_cast<WorkerMessage*>(message);

            std::printf("Server: Received message %d: %s\r\n", i, request->getText().data());
            std::printf("Server: Sending request to driver\r\n");

            DriverMessage driverMessage(request->getText());
            send(driverMessage, recipient);

            if(driverMessage.getStatus() == DriverMessage::FAILURE)
            {
                std::printf("Server: Driver message %d failed\r\n", i);
                respond(request->setStatus(WorkerMessage::FAILURE));
            }
            else
            {
                std::printf("Server: Driver message %d succeeded\r\n", i);
                respond(request->setStatus(WorkerMessage::SUCCESS));
            }
        }

        std::printf("Server: All messages processed\r\n");
    }

    inline void setRecipient(ipc::PortId recipient)
    {
        this->recipient = recipient;
    }

private:
    ipc::PortId recipient;
};

class Driver : public ipc::PortStatic<1024, 10>
{
public:
    Driver() : ipc::PortStatic<1024, 10>("driver", 1) {}

    void process() override
    {
        for(auto i = 0; i < 3; i++)
        {
            ipc::Message* message;
            receive(&message);

            if(message->type != DriverMessage::TYPE)
            {
                std::printf("Driver: Received unsupported message type!\r\n");
                message->output.status = ipc::Message::MESSAGE_NOT_SUPPORTED;
                respond(message);
                continue;
            }

            auto* request = static_cast<DriverMessage*>(message);

            std::printf("Driver: Received message %d: %s\r\n", i, request->getText().data());

            if(i == 2)
                respond(request->setStatus(DriverMessage::FAILURE));
            else
                respond(request->setStatus(DriverMessage::SUCCESS));
        }

        std::printf("Driver: All messages processed\r\n");
    }
};

int main()
{
    FakeTickSource fakeTickSource;
    nps::SchedulerStatic<3> scheduler(fakeTickSource);
    ipc::SystemBusStatic<3> systemBus;
    Client client;
    Server server;
    Driver driver;

    scheduler.add(driver);
    systemBus.add(driver);

    scheduler.add(server);
    systemBus.add(server);
    server.setRecipient(driver.getId());

    scheduler.add(client);
    systemBus.add(client);
    client.setRecipient(server.getId());

    scheduler.run();

    std::printf("wszystkie porty zakończone\n");
}