#include "PointcloudUtils.hpp"
#include "PrintUtils.hpp"
#include <BLK360G2.h>

#include <fstream>
#include <iostream>

namespace sample
{
void checkError();
void cleanup();
void init();
void downloadAndProcessPointCloud();
void handleChunk(std::ofstream& outFile, const Blk360G2_PointCloudChunkAvailableEvent&);
Blk360G2_UUID doScan();
}

namespace
{
Blk360G2_SessionHandle session{Blk360G2_Handle_Null()};
Blk360G2_DataManipulationWorkflowHandle dataManipulationWorkflow{Blk360G2_Handle_Null()};
Blk360G2_MeasurementWorkflowHandle measurementWorkflow{Blk360G2_Handle_Null()};
Blk360G2_SetupHandle setupToDownload{Blk360G2_Handle_Null()};
Blk360G2_ProcessingWorkflowHandle processingWorkflow{Blk360G2_Handle_Null()};
Blk360G2_EventQueueHandle eventQueue{Blk360G2_Handle_Null()};
}

int main()
{
    sample::init();

    const auto setupUuid = sample::doScan();
    sample::checkError();

    setupToDownload = Blk360G2_DataManipulationWorkflow_GetSetupByUuid(dataManipulationWorkflow, setupUuid);
    sample::checkError();

    std::cout << "Downloading point cloud \n";
    sample::downloadAndProcessPointCloud();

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
    Blk360G2_EventQueue_Release(eventQueue);
    Blk360G2_Setup_Release(setupToDownload);
    Blk360G2_DataManipulationWorkflow_Release(dataManipulationWorkflow);
    Blk360G2_ProcessingWorkflow_Release(processingWorkflow);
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

    eventQueue = Blk360G2_EventQueue_New();
    checkError();

    dataManipulationWorkflow = Blk360G2_DataManipulationWorkflow_Create(session);
    checkError();

    measurementWorkflow = Blk360G2_MeasurementWorkflow_Create(session);
    checkError();
}

void handleChunk(std::ofstream& outFile, const Blk360G2_PointCloudChunkAvailableEvent& chunk)
{
    const char* chunkData = Blk360G2_PointCloudChunk_GetData(chunk.handle);
    checkError();

    const auto chunkSize = Blk360G2_PointCloudChunk_GetDataSizeInBytes(chunk.handle);
    checkError();

    common::writeChunk(outFile, chunkData, chunkSize);

    Blk360G2_PointCloudChunk_Release(chunk.handle);
    checkError();
}

Blk360G2_UUID doScan()
{
    auto parameters = Blk360G2_MeasurementParameters_New();
    parameters.scanConfig.density = Blk360G2_PointCloudDensity_Ultralow;
    parameters.enablePointCloud = true;
    parameters.enableImages = false;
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
            std::cout << "New setup uuid: " << Blk360G2_UUID_Serialize(newSetupUuid).uuid << std::endl;
        }
        else if (event.sender.handle == errorSubscription.handle)
        {
            std::cerr << "Measurement could not finish: " << event.error.message << std::endl;
            break;
        }
        else if (event.sender.handle == progressSubscription.handle)
        {
            std::cout << "Measurement progress: " << event.measurementProgress.progress << "%" << std::endl;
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
    return newSetupUuid;
}

void downloadAndProcessPointCloud()
{
    // Initiate download
    const auto dataManipulationOnError = Blk360G2_DataManipulationWorkflow_OnError(dataManipulationWorkflow, eventQueue);
    checkError();

    const auto onDownloadProgress = Blk360G2_DataManipulationWorkflow_OnPointCloudDownloadProgress(dataManipulationWorkflow, eventQueue);
    checkError();

    Blk360G2_DataManipulationWorkflow_DownloadPointCloud(dataManipulationWorkflow, setupToDownload);
    checkError();

    // Initiate processing
    processingWorkflow = Blk360G2_ProcessingWorkflow_Create(session, Blk360G2_ProcessingParameters_New());
    checkError();

    const auto pointCloudChunkAvailable = Blk360G2_ProcessingWorkflow_OnPointCloudChunkAvailable(processingWorkflow, eventQueue);
    checkError();

    const auto pointCloudProgress = Blk360G2_ProcessingWorkflow_OnPointCloudProcessProgress(processingWorkflow, eventQueue);
    checkError();

    const auto pointCloudError = Blk360G2_ProcessingWorkflow_OnPointCloudProcessError(processingWorkflow, eventQueue);
    checkError();

    Blk360G2_ProcessingWorkflow_ProcessPointCloud(processingWorkflow, setupToDownload);
    checkError();

    // Prepare output file
    std::ofstream outFile("pc.csv");
    if (!outFile.is_open())
    {
        std::cerr << "Could not create output file.\n";
        cleanup();
        exit(EXIT_FAILURE);
    }

    outFile << "x;y;z;intensity\n";

    // Gather results
    while (Blk360G2_EventQueue_Wait(eventQueue, 200000))
    {
        checkError();

        if (Blk360G2_EventQueue_IsEmpty(eventQueue))
        {
            checkError();

            std::cerr << "Timeout!\n";
            cleanup();
            exit(EXIT_FAILURE);
        }
        checkError();

        const auto event = Blk360G2_EventQueue_Pop(eventQueue);
        checkError();

        if (event.sender.handle == dataManipulationOnError.handle
            || event.sender.handle == pointCloudError.handle)
        {
            common::print(event.error);
            cleanup();
            exit(EXIT_FAILURE);
        }
        else if (event.sender.handle == onDownloadProgress.handle)
        {
            common::print(event.pointCloudDownloadProgress);
        }
        else if (event.sender.handle == pointCloudProgress.handle)
        {
            const auto& progress = event.pointCloudProcessProgress;

            common::print(event.pointCloudProcessProgress);
            if (progress.progress == 100)
            {
                break;
            }
        }
        else if (event.sender.handle == pointCloudChunkAvailable.handle)
        {
            handleChunk(outFile, event.pointCloudChunkAvailable);
        }
        else
        {
            std::cerr << "Unexpected event." << std::endl;
            cleanup();
            exit(EXIT_FAILURE);
        }
    }

    checkError();
}
}
