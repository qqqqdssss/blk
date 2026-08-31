#include "PrintUtils.hpp"
#include <BLK360G2.h>

#include <chrono>
#include <cstdlib>
#include <iostream>

namespace sample
{
void checkError();
void cleanup();
void init();
void connectionStatusEventLoop();
}

namespace
{
Blk360G2_SessionHandle session{Blk360G2_Handle_Null()};
Blk360G2_EventQueueHandle eventQueue{Blk360G2_Handle_Null()};
}

int main()
{
    sample::init();

    //Get connection status
    const auto connectionStatus = Blk360G2_Session_GetConnectionStatus(session);
    sample::checkError();

    common::print(static_cast<Blk360G2_ConnectionStatus>(connectionStatus));

    // Listen for connection status changes
    sample::connectionStatusEventLoop();

    sample::cleanup();

    return EXIT_SUCCESS;
}

namespace sample
{
void init()
{
    Blk360G2_Api_New(BLK360G2_LIBRARY_VERSION);
    checkError();

    session = Blk360G2_Session_New_Default("10.10.1.1");
    checkError();

    eventQueue = Blk360G2_EventQueue_New();
    checkError();
}

void connectionStatusEventLoop()
{
    const auto connectionStatusSubscription = Blk360G2_Session_OnConnectionStatusChanged(session, eventQueue);
    checkError();

    std::cout << "Waiting for connection status events until timeout..." << std::endl;

    constexpr std::chrono::milliseconds timeout = std::chrono::seconds{30};
    while (Blk360G2_EventQueue_Wait(eventQueue, timeout.count()))
    {
        if (Blk360G2_EventQueue_IsEmpty(eventQueue))
        {
            checkError();

            std::cout << "No more new events after timeout" << std::endl;
            break;
        }

        const Blk360G2_Event event = Blk360G2_EventQueue_Pop(eventQueue);
        checkError();

        if (event.sender.handle == connectionStatusSubscription.handle)
        {
            if (event.connectionStatusChanged.status == Blk360G2_ConnectionStatus_Reconnect)
            {
                std::cout << "Session reconnect request." << std::endl;

                Blk360G2_Session_Reconnect(session);
                checkError();
            }
        }
    }
}

void checkError()
{
    const Blk360G2_Error error = Blk360G2_Api_GetLastError();
    if (error.code != Blk360G2_Error_Ok)
    {
        std::cerr << error.message << std::endl;

        cleanup();

        exit(EXIT_FAILURE);
    }
}

void cleanup()
{
    Blk360G2_EventQueue_Release(eventQueue);
    Blk360G2_Session_Release(session);
    Blk360G2_Api_Release();
}
}
