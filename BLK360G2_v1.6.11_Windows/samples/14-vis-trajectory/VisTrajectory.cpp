#include "PrintUtils.hpp"
#include <BLK360G2.h>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>

namespace sample
{
void checkError();
void init();
void cleanup();
void doScan();
void handleVisEvents();
void printSetupInfo(const std::string& uuid);
}

namespace
{
Blk360G2_SessionHandle session{Blk360G2_Handle_Null()};
Blk360G2_MeasurementWorkflowHandle measurementWorkflow{Blk360G2_Handle_Null()};
Blk360G2_DataManipulationWorkflowHandle dataManipulationWorkflow{Blk360G2_Handle_Null()};
Blk360G2_EventQueueHandle queue{Blk360G2_Handle_Null()};
std::atomic<bool> ready{false};
}

int main()
{
    sample::init();

    Blk360G2_MeasurementWorkflow_StartVisStream(measurementWorkflow);
    sample::checkError();

    std::cout << "Started VIS stream" << std::endl;

    sample::doScan();

    std::thread scanTriggerer([]() {
        do
        {
            std::cout << "Scan finished, please move the scanner and press ENTER to trigger next scan..." << std::endl;
        } while (std::cin.get() != '\n');

        ready = true;
    });

    sample::handleVisEvents();

    scanTriggerer.join();

    Blk360G2_EventQueue_Release(queue);
    sample::checkError();

    sample::doScan();

    Blk360G2_MeasurementWorkflow_StopVisStream(measurementWorkflow);
    sample::checkError();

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
    Blk360G2_MeasurementWorkflow_Release(measurementWorkflow);
    Blk360G2_DataManipulationWorkflow_Release(dataManipulationWorkflow);
    Blk360G2_Session_Release(session);
    Blk360G2_Api_Release();
}

void handleVisEvents()
{
    queue = Blk360G2_EventQueue_New();
    checkError();

    auto visStartedSubscription = Blk360G2_MeasurementWorkflow_OnVisStarted(measurementWorkflow, queue);
    checkError();
    auto visStoppedSubscription = Blk360G2_MeasurementWorkflow_OnVisStopped(measurementWorkflow, queue);
    checkError();
    auto visRunningSubscription = Blk360G2_MeasurementWorkflow_OnVisRunning(measurementWorkflow, queue);
    checkError();
    auto visErrorSubscription = Blk360G2_MeasurementWorkflow_OnVisError(measurementWorkflow, queue);
    checkError();

    while (!ready.load() && Blk360G2_EventQueue_Wait(queue, 5000))
    {
        checkError();

        if (Blk360G2_EventQueue_IsEmpty(queue))
        {
            continue;
        }

        const auto event = Blk360G2_EventQueue_Pop(queue);
        checkError();

        if (event.sender.handle == visErrorSubscription.handle)
        {
            std::cerr << "Vis error: " << event.visError.message << std::endl;
            break;
        }
        else if (event.sender.handle == visRunningSubscription.handle)
        {
            common::print(event.visRunning);
        }
        else if (event.sender.handle == visStoppedSubscription.handle)
        {
            std::cout << "Received VisStopped event" << std::endl;
        }
        else if (event.sender.handle == visStartedSubscription.handle)
        {
            std::cout << "Received VisStarted event" << std::endl;
        }
        else
        {
            std::cerr << "Received an unexpected event" << std::endl;
            break;
        }
    }
}

void doScan()
{
    Blk360G2_StringUUID setupUUID{};

    queue = Blk360G2_EventQueue_New();
    checkError();

    const auto errorSubscription = Blk360G2_MeasurementWorkflow_OnError(measurementWorkflow, queue);
    checkError();
    const auto progressSubscription = Blk360G2_MeasurementWorkflow_OnMeasurementProgress(measurementWorkflow, queue);
    checkError();

    auto parameters = Blk360G2_MeasurementParameters_New();
    parameters.scanConfig.density = Blk360G2_PointCloudDensity_Ultralow;
    parameters.enablePointCloud = true;
    parameters.enableImages = false;
    parameters.visConfig.visMode = Blk360G2_VisMode_Enabled;

    Blk360G2_MeasurementWorkflow_Start(measurementWorkflow, parameters, nullptr);
    checkError();

    std::cout << "Started measurement" << std::endl;
    common::print(parameters);

    while (Blk360G2_EventQueue_Wait(queue, 15000))
    {
        checkError();

        if (Blk360G2_EventQueue_IsEmpty(queue))
        {
            checkError();
            std::cout << "Event queue reached timeout without an event" << std::endl;
            break;
        }

        const auto event = Blk360G2_EventQueue_Pop(queue);
        checkError();

        if (event.sender.handle == errorSubscription.handle)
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
                setupUUID = Blk360G2_UUID_Serialize(event.measurementProgress.setupUuid);
                break;
            }
        }
        else
        {
            std::cerr << "Received an unexpected event" << std::endl;
            break;
        }
    }

    printSetupInfo(std::string(setupUUID.uuid));

    Blk360G2_EventQueue_Release(queue);
    checkError();
}

void printSetupInfo(const std::string& uuid)
{
    std::cout << "Printing setup info" << std::endl;

    const auto parsedUuid = Blk360G2_UUID_Parse(uuid.c_str());
    checkError();

    const auto setupHandle = Blk360G2_DataManipulationWorkflow_GetSetupByUuid(dataManipulationWorkflow, Blk360G2_UUID_Deserialize(parsedUuid));
    checkError();

    const auto metadata = Blk360G2_Setup_GetMetadata(setupHandle);
    checkError();

    common::print(metadata);

    Blk360G2_Setup_Release(setupHandle);
    checkError();
}
}
