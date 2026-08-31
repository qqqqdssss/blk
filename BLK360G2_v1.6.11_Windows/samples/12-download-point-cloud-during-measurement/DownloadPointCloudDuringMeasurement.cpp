#include "PointcloudUtils.hpp"

#include <BLK360G2.h>

#include "PrintUtils.hpp"
#include <chrono>
#include <fstream>
#include <iostream>

namespace
{
auto session = Blk360G2_SessionHandle{Blk360G2_Handle_Null()};
auto measurementWorkflow = Blk360G2_MeasurementWorkflowHandle{Blk360G2_Handle_Null()};
auto queue = Blk360G2_EventQueueHandle{Blk360G2_Handle_Null()};
auto dataManipulationWorkflow = Blk360G2_DataManipulationWorkflowHandle{Blk360G2_Handle_Null()};
auto setup = Blk360G2_SetupHandle{Blk360G2_Handle_Null()};
auto processingWorkflow = Blk360G2_ProcessingWorkflowHandle{Blk360G2_Handle_Null()};
auto onMeasurementError = Blk360G2_SubscriptionHandle{Blk360G2_Handle_Null()};
auto onMeasurementProgress = Blk360G2_SubscriptionHandle{Blk360G2_Handle_Null()};
auto onDataManipulationWorkflowError = Blk360G2_SubscriptionHandle{Blk360G2_Handle_Null()};
auto onPointCloudDownloadProgress = Blk360G2_SubscriptionHandle{Blk360G2_Handle_Null()};
auto onPointCloudChunk = Blk360G2_SubscriptionHandle{Blk360G2_Handle_Null()};
auto onPointCloudProcessProgress = Blk360G2_SubscriptionHandle{Blk360G2_Handle_Null()};
auto onPointCloudProcessError = Blk360G2_SubscriptionHandle{Blk360G2_Handle_Null()};
auto onSetupStarted = Blk360G2_SubscriptionHandle{Blk360G2_Handle_Null()};

bool isSubscription(const Blk360G2_Event& event, const Blk360G2_SubscriptionHandle sub)
{
    return event.sender.handle == sub.handle;
}
}

namespace sample
{
void init();
void startMeasurement();
void waitForSetup();
void checkError();
void cleanup();
void handleScanEvents();
void handleChunk(std::ofstream& outFile, const Blk360G2_PointCloudChunkAvailableEvent&);
}

int main()
{
    sample::init();
    sample::startMeasurement();
    sample::waitForSetup();
    sample::handleScanEvents();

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

    measurementWorkflow = Blk360G2_MeasurementWorkflow_Create(session);
    checkError();

    dataManipulationWorkflow = Blk360G2_DataManipulationWorkflow_Create(session);
    checkError();

    queue = Blk360G2_EventQueue_New();
    checkError();

    processingWorkflow = Blk360G2_ProcessingWorkflow_Create(session, Blk360G2_ProcessingParameters_New());
    checkError();

    onMeasurementError = Blk360G2_MeasurementWorkflow_OnError(measurementWorkflow, queue);
    checkError();

    onMeasurementProgress = Blk360G2_MeasurementWorkflow_OnMeasurementProgress(measurementWorkflow, queue);
    checkError();

    onDataManipulationWorkflowError = Blk360G2_DataManipulationWorkflow_OnError(dataManipulationWorkflow, queue);
    checkError();

    onPointCloudDownloadProgress = Blk360G2_DataManipulationWorkflow_OnPointCloudDownloadProgress(dataManipulationWorkflow, queue);
    checkError();

    onPointCloudChunk = Blk360G2_ProcessingWorkflow_OnPointCloudChunkAvailable(processingWorkflow, queue);
    checkError();

    onPointCloudProcessProgress = Blk360G2_ProcessingWorkflow_OnPointCloudProcessProgress(processingWorkflow, queue);
    checkError();

    onPointCloudProcessError = Blk360G2_ProcessingWorkflow_OnPointCloudProcessError(processingWorkflow, queue);
    checkError();

    onSetupStarted = Blk360G2_MeasurementWorkflow_OnSetupStarted(measurementWorkflow, queue);
    checkError();
}

void startMeasurement()
{
    auto parameters = Blk360G2_MeasurementParameters_New();
    parameters.scanConfig.density = Blk360G2_PointCloudDensity_Ultralow;
    parameters.enablePointCloud = true;
    parameters.enableImages = false;
    parameters.visConfig.visMode = Blk360G2_VisMode_Disabled;

    Blk360G2_MeasurementWorkflow_Start(measurementWorkflow, parameters, nullptr);
    checkError();
}

void waitForSetup()
{
    while (Blk360G2_EventQueue_Wait(queue, 10000))
    {
        checkError();

        if (Blk360G2_EventQueue_IsEmpty(queue))
        {
            checkError();
            std::cerr << "Event queue reached timeout without an event" << std::endl;
            cleanup();
            exit(EXIT_FAILURE);
        }

        const auto event = Blk360G2_EventQueue_Pop(queue);
        checkError();

        if (isSubscription(event, onMeasurementError))
        {
            common::print(event.error);
            cleanup();
            exit(EXIT_FAILURE);
        }
        else if (isSubscription(event, onSetupStarted))
        {
            setup = Blk360G2_DataManipulationWorkflow_GetSetupByUuid(dataManipulationWorkflow, event.setupStarted.setupUuid);
            checkError();
            break;
        }
    }

    if (setup.handle == Blk360G2_Handle_Null())
    {
        std::cerr << "Did not receive progress event with setup uuid.";
        cleanup();
        exit(EXIT_FAILURE);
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
    Blk360G2_EventQueue_Release(queue);
    Blk360G2_Setup_Release(setup);
    Blk360G2_ProcessingWorkflow_Release(processingWorkflow);
    Blk360G2_MeasurementWorkflow_Release(measurementWorkflow);
    Blk360G2_DataManipulationWorkflow_Release(dataManipulationWorkflow);
    Blk360G2_Session_Release(session);
    Blk360G2_Api_Release();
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

void handleScanEvents()
{
    auto outFile = std::ofstream{"pc.csv"};
    if (!outFile.is_open())
    {
        std::cerr << "Could not create output file.\n";
        cleanup();
        exit(EXIT_FAILURE);
    }

    Blk360G2_DataManipulationWorkflow_DownloadPointCloud(dataManipulationWorkflow, setup);
    checkError();

    Blk360G2_ProcessingWorkflow_ProcessPointCloud(processingWorkflow, setup);
    checkError();

    while (Blk360G2_EventQueue_Wait(queue, 10000))
    {
        checkError();

        if (Blk360G2_EventQueue_IsEmpty(queue))
        {
            checkError();

            std::cerr << "Queue timed out.\n";
            cleanup();
            exit(EXIT_FAILURE);
        }

        const auto event = Blk360G2_EventQueue_Pop(queue);
        checkError();

        if (isSubscription(event, onDataManipulationWorkflowError) || isSubscription(event, onPointCloudProcessError) || isSubscription(event, onMeasurementError))
        {
            common::print(event.error);
            cleanup();
            exit(EXIT_FAILURE);
        }
        else if (isSubscription(event, onPointCloudDownloadProgress))
        {
            common::print(event.pointCloudDownloadProgress);
        }
        else if (isSubscription(event, onPointCloudProcessProgress))
        {
            common::print(event.pointCloudProcessProgress);
            if (event.pointCloudProcessProgress.progress == 100)
            {
                break;
            }
        }
        else if (isSubscription(event, onPointCloudChunk))
        {
            handleChunk(outFile, event.pointCloudChunkAvailable);
        }
        else if (isSubscription(event, onMeasurementProgress))
        {
            common::print(event.measurementProgress);
        }
        else
        {
            std::cerr << "Unexpected event.\n";
        }
    }
}
}
