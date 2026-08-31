#include "PrintUtils.hpp"
#include <BLK360G2.h>
#include <fstream>

#include <iostream>
#include <vector>

namespace sample
{
void checkError();
void cleanup();
void init();
Blk360G2_UUID doScan();
void downloadServiceReport(const std::vector<Blk360G2_SetupHandle>& setups, const std::string& description);
}

namespace
{
Blk360G2_SessionHandle session{Blk360G2_Handle_Null()};
Blk360G2_DataManipulationWorkflowHandle dataManipulationWorkflow{Blk360G2_Handle_Null()};
Blk360G2_MeasurementWorkflowHandle measurementWorkflow{Blk360G2_Handle_Null()};
Blk360G2_EventQueueHandle eventQueue{Blk360G2_Handle_Null()};
Blk360G2_SetupHandle setup{Blk360G2_Handle_Null()};
}

int main()
{
    sample::init();

    const auto setupUuid = sample::doScan();

    setup = Blk360G2_DataManipulationWorkflow_GetSetupByUuid(dataManipulationWorkflow, setupUuid);
    sample::checkError();

    sample::downloadServiceReport({setup}, "Description of the issue.");

    sample::cleanup();
    return EXIT_SUCCESS;
}

namespace sample
{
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
    Blk360G2_Setup_Release(setup);
    Blk360G2_EventQueue_Release(eventQueue);
    Blk360G2_DataManipulationWorkflow_Release(dataManipulationWorkflow);
    Blk360G2_MeasurementWorkflow_Release(measurementWorkflow);
    Blk360G2_Session_Release(session);
    Blk360G2_Api_Release();
}

void init()
{
    Blk360G2_Api_New(BLK360G2_LIBRARY_VERSION);
    checkError();

    session = Blk360G2_Session_New_Default("10.10.1.1");
    checkError();

    dataManipulationWorkflow = Blk360G2_DataManipulationWorkflow_Create(session);
    checkError();

    measurementWorkflow = Blk360G2_MeasurementWorkflow_Create(session);
    checkError();

    eventQueue = Blk360G2_EventQueue_New();
    checkError();
}

void downloadServiceReport(const std::vector<Blk360G2_SetupHandle>& setups, const std::string& description)
{
    static constexpr uint32_t CHUNK_SIZE = 1024 * 1024 * 2;

    Blk360G2_ServiceReportCreateParameters parameters{};
    parameters.type = Blk360G2_ServiceReportType_Original;

    const auto srArchive = Blk360G2_ServiceReport_Create(parameters);
    checkError();

    Blk360G2_ServiceReportArchive_SetDescription(srArchive, description.c_str());
    checkError();

    for (const auto& setupHandle : setups)
    {
        Blk360G2_ServiceReportArchive_AddSetup(srArchive, setupHandle);
        checkError();
    }

    std::cout << "Packing setup(s) to service report.\n";

    const auto stream = Blk360G2_ServiceReportArchive_DownloadStream(session, srArchive);
    checkError();

    std::string buffer(CHUNK_SIZE, '\0');

    const uint32_t totalSize = Blk360G2_Stream_Size(stream);
    checkError();

    std::cout << "Size to download: " << totalSize / 1024 / 1024 << " MiB\n";
    std::cout << "Download started.\n";

    uint32_t leftToDownload = totalSize;

    std::ofstream output("service_report.tar.gz", std::ios::binary);

    while (Blk360G2_Stream_Size(stream))
    {
        checkError();
        const auto expectedToDownload = std::min(CHUNK_SIZE, leftToDownload);

        const auto bytesDownloaded = Blk360G2_Stream_Read(stream, buffer.data(), expectedToDownload);
        checkError();

        if (expectedToDownload != bytesDownloaded)
        {
            std::cerr << "Read different number of bytes than expected: " << bytesDownloaded << std::endl;

            cleanup();
            exit(EXIT_FAILURE);
        }

        output.write(buffer.data(), bytesDownloaded);

        leftToDownload -= bytesDownloaded;
        std::cout << "Download progress: " << static_cast<float>(totalSize - leftToDownload) / static_cast<float>(totalSize) * 100 << "%\n";
    }
    checkError();

    Blk360G2_Stream_Release(stream);
    checkError();

    Blk360G2_ServiceReportArchive_Release(srArchive);
    checkError();
}

Blk360G2_UUID doScan()
{
    auto parameters = Blk360G2_MeasurementParameters_New();
    parameters.scanConfig.density = Blk360G2_PointCloudDensity_Ultralow;
    parameters.enablePointCloud = true;
    parameters.imagingConfig.imagingMode = Blk360G2_ImagingMode_LDR;
    parameters.enableImages = true;
    parameters.visConfig.visMode = Blk360G2_VisMode_Disabled;

    const auto errorSubscription = Blk360G2_MeasurementWorkflow_OnError(measurementWorkflow, eventQueue);
    checkError();
    const auto progressSubscription = Blk360G2_MeasurementWorkflow_OnMeasurementProgress(measurementWorkflow, eventQueue);
    checkError();
    const auto setupStartedSubscription = Blk360G2_MeasurementWorkflow_OnSetupStarted(measurementWorkflow, eventQueue);
    checkError();

    Blk360G2_MeasurementWorkflow_Start(measurementWorkflow, parameters, nullptr);
    checkError();
    std::cout << "Started measurement" << std::endl;

    Blk360G2_UUID newSetupUuid{};

    while (Blk360G2_EventQueue_Wait(eventQueue, 10000))
    {
        checkError();

        if (Blk360G2_EventQueue_IsEmpty(eventQueue))
        {
            checkError();
            std::cout << "Event queue reached timeout without an event" << std::endl;
            break;
        }

        const auto event = Blk360G2_EventQueue_Pop(eventQueue);
        checkError();

        if (event.sender.handle == setupStartedSubscription.handle)
        {
            newSetupUuid = event.setupStarted.setupUuid;
            common::print(event.setupStarted);
        }
        else if (event.sender.handle == errorSubscription.handle)
        {
            common::print(event.error);
            break;
        }
        else if (event.sender.handle == progressSubscription.handle)
        {
            common::print(event.measurementProgress);
            if (event.measurementProgress.progress == 100u)
            {
                std::cout << "Measurement finished successfully!" << std::endl;
                break;
            }
        }
        else
        {
            std::cerr << "Received an unexpected event" << std::endl;
            break;
        }
    }
    checkError();

    return newSetupUuid;
}
}
