#include "PrintUtils.hpp"
#include <BLK360G2.h>

#include <array>
#include <fstream>
#include <iostream>
#include <memory>

namespace sample
{
void uploadFirmware();
void monitorUpdateStatus();
void checkError();
void cleanup();
}

namespace
{
Blk360G2_SessionHandle session{Blk360G2_Handle_Null()};
Blk360G2_FirmwareUpdateWorkflowHandle firmwareUpdateWorkflow{Blk360G2_Handle_Null()};
Blk360G2_StreamHandle uploadStream;
Blk360G2_EventQueueHandle eventQueue;
}

int main()
{
    Blk360G2_Api_New(BLK360G2_LIBRARY_VERSION);
    sample::checkError();

    session = Blk360G2_Session_New_Default("10.10.1.1");
    sample::checkError();

    firmwareUpdateWorkflow = Blk360G2_FirmwareUpdateWorkflow_Create(session);
    sample::checkError();

    eventQueue = Blk360G2_EventQueue_New();
    sample::checkError();

    sample::uploadFirmware();
    sample::monitorUpdateStatus();
    sample::cleanup();

    return EXIT_SUCCESS;
}

namespace sample
{
void uploadFirmware()
{
    const char* updateFilePath = "path/to/ota.zip";

    std::ifstream file(updateFilePath, std::ios::binary | std::ios::ate);

    if (!file.is_open())
    {
        cleanup();
        exit(EXIT_FAILURE);
    }

    const auto fileSize = file.tellg();
    file.seekg(0);

    uploadStream = Blk360G2_FirmwareUpdateWorkflow_UploadStream(firmwareUpdateWorkflow, fileSize);
    sample::checkError();

    static constexpr auto BUFFER_SIZE = 4 * 1024 * 1024;

    const auto buffer = std::make_unique<std::array<char, BUFFER_SIZE>>();
    size_t totalBytesRead = 0;

    while (!file.eof())
    {
        file.read(buffer->data(), static_cast<std::streamsize>(buffer->size()));
        const auto readCount = file.gcount();

        Blk360G2_Stream_Write(uploadStream, buffer->data(), static_cast<uint32_t>(readCount));
        sample::checkError();

        totalBytesRead += readCount;

        const auto percentProgress = 100 * totalBytesRead / fileSize;
        std::cout << "Upload progress: " << percentProgress << '%' << std::endl;
    }

    Blk360G2_Stream_Release(uploadStream);
    uploadStream.handle = Blk360G2_Handle_Null();
    sample::checkError();
}

void monitorUpdateStatus()
{
    {
        const auto currentStatus = Blk360G2_FirmwareUpdateWorkflow_GetStatus(firmwareUpdateWorkflow);
        sample::checkError();

        common::print(currentStatus);
    }

    const auto onStatus = Blk360G2_FirmwareUpdateWorkflow_OnStatus(firmwareUpdateWorkflow, eventQueue);
    sample::checkError();

    const auto onStreamStop = Blk360G2_FirmwareUpdateWorkflow_OnStreamStop(firmwareUpdateWorkflow, eventQueue);
    sample::checkError();

    const auto onError = Blk360G2_FirmwareUpdateWorkflow_OnError(firmwareUpdateWorkflow, eventQueue);
    sample::checkError();

    Blk360G2_FirmwareUpdateWorkflow_StartStatusStream(firmwareUpdateWorkflow);
    sample::checkError();

    while (Blk360G2_EventQueue_Wait(eventQueue, 5 * 1000))
    {
        sample::checkError();

        if (Blk360G2_EventQueue_IsEmpty(eventQueue))
        {
            sample::checkError();
            cleanup();
            exit(EXIT_FAILURE);
        }
        sample::checkError();

        const auto event = Blk360G2_EventQueue_Pop(eventQueue);
        sample::checkError();

        if (event.sender.handle == onStatus.handle)
        {
            common::print(event.firmwareUpdateStatus);
        }
        else if (event.sender.handle == onStreamStop.handle)
        {
            std::cout << "Device closed update status stream. Finished!\n";
            break;
        }
        else if (event.sender.handle == onError.handle)
        {
            common::print(event.error);
            break;
        }
    }
    sample::checkError();

    Blk360G2_FirmwareUpdateWorkflow_StopStatusStream(firmwareUpdateWorkflow);
    sample::checkError();
}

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
    if (!Blk360G2_Handle_IsNull(uploadStream.handle))
    {
        Blk360G2_Stream_Release(uploadStream);
    }

    Blk360G2_EventQueue_Release(eventQueue);
    Blk360G2_FirmwareUpdateWorkflow_Release(firmwareUpdateWorkflow);
    Blk360G2_Session_Release(session);
    Blk360G2_Api_Release();
}
}
