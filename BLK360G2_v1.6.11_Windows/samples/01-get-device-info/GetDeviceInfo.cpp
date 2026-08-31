#include "PrintUtils.hpp"
#include <BLK360G2.h>

#include <algorithm>
#include <cstdlib>
#include <iostream>

namespace sample
{
void checkError();
void cleanup();
}

namespace
{
Blk360G2_SessionHandle session{Blk360G2_Handle_Null()};
Blk360G2_DeviceConfigWorkflowHandle deviceConfigWorkflow{Blk360G2_Handle_Null()};
}

int main()
{
    Blk360G2_Api_New(BLK360G2_LIBRARY_VERSION);
    sample::checkError();

    session = Blk360G2_Session_New_Default("10.10.1.1");
    sample::checkError();

    deviceConfigWorkflow = Blk360G2_DeviceConfigWorkflow_Create(session);
    sample::checkError();

    const auto deviceInfo = Blk360G2_DeviceConfigWorkflow_GetDeviceInfo(deviceConfigWorkflow);
    sample::checkError();

    common::print(deviceInfo);

    const auto deviceStatus = Blk360G2_DeviceConfigWorkflow_GetDeviceStatus(deviceConfigWorkflow);
    sample::checkError();

    common::print(deviceStatus);

    sample::cleanup();

    return EXIT_SUCCESS;
}

namespace sample
{
void checkError()
{
    Blk360G2_Error error = Blk360G2_Api_GetLastError();

    if (error.code != Blk360G2_Error_Ok)
    {
        std::cerr << error.message << std::endl;

        cleanup();

        exit(EXIT_FAILURE);
    }
}

void cleanup()
{
    Blk360G2_DeviceConfigWorkflow_Release(deviceConfigWorkflow);
    Blk360G2_Session_Release(session);
    Blk360G2_Api_Release();
}
}
