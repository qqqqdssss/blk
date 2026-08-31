#include "ImageUtils.hpp"
#include "PrintUtils.hpp"
#include <BLK360G2.h>

#include <algorithm>
#include <iomanip>
#include <iostream>

namespace sample
{
void checkError();
void cleanup();
void init();
Blk360G2_UUID doScan();
void processOfficeImages();
}

namespace
{
Blk360G2_SessionHandle session{Blk360G2_Handle_Null()};
Blk360G2_EventQueueHandle eventQueue{Blk360G2_Handle_Null()};
Blk360G2_DataManipulationWorkflowHandle dataManipulationWorkflow{Blk360G2_Handle_Null()};
Blk360G2_MeasurementWorkflowHandle measurementWorkflow{Blk360G2_Handle_Null()};
Blk360G2_SetupHandle setupHandle{Blk360G2_Handle_Null()};
}

int main()
{
    sample::init();

    const auto setupUuid = sample::doScan();
    sample::checkError();

    setupHandle = Blk360G2_DataManipulationWorkflow_GetSetupByUuid(dataManipulationWorkflow, setupUuid);
    sample::checkError();

    sample::processOfficeImages();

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

void init()
{
    Blk360G2_Api_New(BLK360G2_LIBRARY_VERSION);
    checkError();

    session = Blk360G2_Session_New_Default("10.10.1.1");
    checkError();

    eventQueue = Blk360G2_EventQueue_New();
    checkError();

    measurementWorkflow = Blk360G2_MeasurementWorkflow_Create(session);
    checkError();

    dataManipulationWorkflow = Blk360G2_DataManipulationWorkflow_Create(session);
    checkError();
}

void cleanup()
{
    Blk360G2_EventQueue_Release(eventQueue);
    Blk360G2_Setup_Release(setupHandle);
    Blk360G2_DataManipulationWorkflow_Release(dataManipulationWorkflow);
    Blk360G2_MeasurementWorkflow_Release(measurementWorkflow);
    Blk360G2_Session_Release(session);
    Blk360G2_Api_Release();
}

Blk360G2_UUID doScan()
{
    auto parameters = Blk360G2_MeasurementParameters_New();
    parameters.scanConfig.density = Blk360G2_PointCloudDensity_Ultralow;
    parameters.imagingConfig.imagingMode = Blk360G2_ImagingMode_LDR;
    parameters.enablePointCloud = true;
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
    return newSetupUuid;
}

void processOfficeImages()
{
    // Subscribe to events
    const auto onGetOfficeImagesProgress = Blk360G2_DataManipulationWorkflow_OnGetOfficeImagesProgress(dataManipulationWorkflow, eventQueue);
    checkError();
    const auto onImageReady = Blk360G2_DataManipulationWorkflow_OnImageReady(dataManipulationWorkflow, eventQueue);
    checkError();
    const auto onError = Blk360G2_DataManipulationWorkflow_OnError(dataManipulationWorkflow, eventQueue);
    checkError();

    // Process images
    Blk360G2_DataManipulationWorkflow_GetOfficeImages(dataManipulationWorkflow, setupHandle);
    checkError();

    while (Blk360G2_EventQueue_Wait(eventQueue, 50000))
    {
        checkError();

        if (Blk360G2_EventQueue_IsEmpty(eventQueue))
        {
            checkError();
            std::cout << "Event queue timeout.\n";
            cleanup();
            exit(EXIT_FAILURE);
        }

        const auto event = Blk360G2_EventQueue_Pop(eventQueue);
        checkError();

        if (event.sender.handle == onGetOfficeImagesProgress.handle)
        {
            common::print(event.getOfficeImagesProgress);
            if (event.getOfficeImagesProgress.progressStatus == Blk360G2_GetImageProgressStatus_Done)
            {
                break;
            }
        }
        else if (event.sender.handle == onError.handle)
        {
            std::cerr << "GetOfficeImages Error: " << event.error.message << std::endl;
            cleanup();
            exit(EXIT_FAILURE);
        }
        else if (event.sender.handle == onImageReady.handle)
        {
            common::print(event.imageReady);

            const auto dataSize = Blk360G2_Image_GetDataSizeInBytes(event.imageReady.imageHandle);
            checkError();
            const auto dataPtr = Blk360G2_Image_GetData(event.imageReady.imageHandle);
            checkError();

            const auto processedImageMetadata = Blk360G2_Image_GetMetadata(event.imageReady.imageHandle);
            checkError();

            common::saveImageToFile(dataSize, dataPtr, processedImageMetadata);

            Blk360G2_Image_Release(event.imageReady.imageHandle);
            checkError();
        }
        checkError();
    }
}
}
