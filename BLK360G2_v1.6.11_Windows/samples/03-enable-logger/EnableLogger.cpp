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
}

namespace
{
Blk360G2_SessionHandle session{Blk360G2_Handle_Null()};
Blk360G2_EventQueueHandle eventQueue{Blk360G2_Handle_Null()};
}

int main()
{
    sample::init();

    const auto connectionStatus = Blk360G2_Session_GetConnectionStatus(session);
    sample::checkError();

    common::print(static_cast<Blk360G2_ConnectionStatus>(connectionStatus));

    sample::cleanup();

    return EXIT_SUCCESS;
}

namespace sample
{
void init()
{
    bool truncateFile = true;
    BLK360G2_Encoded_Logger_Config loggerConfig = {truncateFile, "log.log"};

    bool loggerEnabled = true;
    BLK360G2_Api_Config apiConfig = {loggerEnabled, loggerConfig};

    Blk360G2_Api_New_With_Config(BLK360G2_LIBRARY_VERSION, apiConfig);
    checkError();

    session = Blk360G2_Session_New_Default("10.10.1.1");
    checkError();

    eventQueue = Blk360G2_EventQueue_New();
    checkError();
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
