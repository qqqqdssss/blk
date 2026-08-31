#include "PrintUtils.hpp"
#include <BLK360G2.h>

#include <iostream>

namespace sample
{
void checkError();
void cleanup();
void init();
void listBundles();
void listBundleSetups();
void getBundleBySetupUuid(const Blk360G2_UUID&);
Blk360G2_UUID doScan();
}

namespace
{
Blk360G2_SessionHandle session{Blk360G2_Handle_Null()};
Blk360G2_DataManipulationWorkflowHandle dataManipulationWorkflow{Blk360G2_Handle_Null()};
Blk360G2_MeasurementWorkflowHandle measurementWorkflow{Blk360G2_Handle_Null()};
Blk360G2_EventQueueHandle eventQueue{Blk360G2_Handle_Null()};
Blk360G2_BundleHandle bundle{Blk360G2_Handle_Null()};
Blk360G2_SetupHandle setupHandle{Blk360G2_Handle_Null()};
Blk360G2_Transaction transaction;
}

int main()
{
    sample::init();

    // ListBundles
    sample::listBundles();
    sample::checkError();

    // CreateBundle
    std::cout << "Creating a new bundle" << '\n';
    bundle = Blk360G2_DataManipulationWorkflow_Bundle_Create(dataManipulationWorkflow, "bundle 1");
    sample::checkError();

    // DoScan
    const auto setupUuid = sample::doScan();
    sample::checkError();

    // BundleAddSetups
    std::cout << "Adding setup to bundle" << '\n';
    Blk360G2_DataManipulationWorkflow_Bundle_AddSetup(dataManipulationWorkflow, bundle, setupUuid);
    sample::checkError();

    Blk360G2_DataManipulationWorkflow_Bundle_RefreshMetadata(dataManipulationWorkflow, bundle);

    setupHandle = Blk360G2_DataManipulationWorkflow_GetSetupByUuid(dataManipulationWorkflow, setupUuid);

    // SetupDeleteForce
    std::cout << "Removing setup from bundle" << '\n';
    transaction = Blk360G2_DataManipulationWorkflow_Transaction_Open(dataManipulationWorkflow);
    {
        Blk360G2_DataManipulationWorkflow_Setup_Delete_Force(dataManipulationWorkflow, setupHandle);
        sample::checkError();
    }

    Blk360G2_DataManipulationWorkflow_Transaction_Commit(dataManipulationWorkflow, transaction);
    sample::checkError();

    Blk360G2_DataManipulationWorkflow_Bundle_RefreshMetadata(dataManipulationWorkflow, bundle);

    Blk360G2_DataManipulationWorkflow_Bundle_Delete(dataManipulationWorkflow, bundle);
    // ListBundleSetups
    sample::listBundleSetups();
    sample::checkError();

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
    Blk360G2_Bundle_Release(bundle);
    Blk360G2_DataManipulationWorkflow_Release(dataManipulationWorkflow);
    Blk360G2_MeasurementWorkflow_Release(measurementWorkflow);
    Blk360G2_Session_Release(session);
    Blk360G2_Setup_Release(setupHandle);
    Blk360G2_Api_Release();
}

void init()
{
    Blk360G2_Api_New(BLK360G2_LIBRARY_VERSION);
    sample::checkError();

    session = Blk360G2_Session_New_Default("10.10.1.1");
    sample::checkError();

    measurementWorkflow = Blk360G2_MeasurementWorkflow_Create(session);
    sample::checkError();

    dataManipulationWorkflow = Blk360G2_DataManipulationWorkflow_Create(session);
    sample::checkError();

    eventQueue = Blk360G2_EventQueue_New();
    sample::checkError();
}

void listBundles()
{
    std::cout << "Listing bundles" << '\n';

    Blk360G2_BundleEnumeratorHandle bundlesEnumerator = Blk360G2_DataManipulationWorkflow_ListAllBundles(dataManipulationWorkflow);
    sample::checkError();

    while (Blk360G2_BundleEnumerator_MoveNext(bundlesEnumerator))
    {
        sample::checkError();

        const auto bundleHandle = Blk360G2_BundleEnumerator_GetCurrent(bundlesEnumerator);
        sample::checkError();

        const auto bundleMetadata = Blk360G2_Bundle_GetMetadata(bundleHandle);
        sample::checkError();

        std::cout << "Bundle " << Blk360G2_UUID_Serialize(bundleMetadata.uuid).uuid << '\n';

        Blk360G2_Bundle_Release(bundleHandle);
        sample::checkError();
    }
    Blk360G2_BundleEnumerator_Release(bundlesEnumerator);
    sample::checkError();
}

Blk360G2_UUID doScan()
{
    auto parameters = Blk360G2_MeasurementParameters_New();
    parameters.scanConfig.density = Blk360G2_PointCloudDensity_Ultralow;
    parameters.enablePointCloud = true;
    parameters.enableImages = false;
    parameters.visConfig.visMode = Blk360G2_VisMode_Disabled;

    const auto errorSubscription = Blk360G2_MeasurementWorkflow_OnError(measurementWorkflow, eventQueue);
    sample::checkError();
    const auto progressSubscription = Blk360G2_MeasurementWorkflow_OnMeasurementProgress(measurementWorkflow, eventQueue);
    sample::checkError();
    const auto setupStartedSubscription = Blk360G2_MeasurementWorkflow_OnSetupStarted(measurementWorkflow, eventQueue);
    checkError();

    Blk360G2_MeasurementWorkflow_Start(measurementWorkflow, parameters, nullptr);
    sample::checkError();

    std::cout << "Started measurement" << std::endl;

    Blk360G2_UUID newSetupUuid{};

    while (Blk360G2_EventQueue_Wait(eventQueue, 10000))
    {
        sample::checkError();

        if (Blk360G2_EventQueue_IsEmpty(eventQueue))
        {
            sample::checkError();
            std::cout << "Event queue reached timeout without an event" << std::endl;
            break;
        }

        const auto event = Blk360G2_EventQueue_Pop(eventQueue);
        sample::checkError();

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
    return newSetupUuid;
}

void listBundleSetups()
{
    std::cout << "Listing bundle setups" << '\n';

    const auto bundleUuid = Blk360G2_Bundle_GetMetadata(bundle).uuid;

    Blk360G2_SetupEnumeratorHandle setupsEnumerator = Blk360G2_DataManipulationWorkflow_ListBundleSetups(dataManipulationWorkflow, bundleUuid);
    sample::checkError();

    while (Blk360G2_SetupEnumerator_MoveNext(setupsEnumerator))
    {
        sample::checkError();

        const auto currentSetupHandle = Blk360G2_SetupEnumerator_GetCurrent(setupsEnumerator);
        sample::checkError();

        const auto setupMetadata = Blk360G2_Setup_GetMetadata(currentSetupHandle);
        sample::checkError();

        std::cout << "Setup " << Blk360G2_UUID_Serialize(setupMetadata.uuid).uuid << '\n';

        Blk360G2_Setup_Release(currentSetupHandle);
        sample::checkError();
    }
    Blk360G2_SetupEnumerator_Release(setupsEnumerator);
    sample::checkError();
}

void getBundleBySetupUuid(const Blk360G2_UUID& newSetupUuid)
{
    std::cout << "Listing bundles by setup uuid" << '\n';

    Blk360G2_BundleHandle bundleHandle = Blk360G2_DataManipulationWorkflow_GetBundleBySetupUuid(dataManipulationWorkflow, newSetupUuid);
    sample::checkError();

    const auto bundleMetadata = Blk360G2_Bundle_GetMetadata(bundleHandle);
    sample::checkError();

    std::cout << "Bundle " << Blk360G2_UUID_Serialize(bundleMetadata.uuid).uuid << '\n';

    Blk360G2_Bundle_Release(bundleHandle);
    sample::checkError();
}
}
