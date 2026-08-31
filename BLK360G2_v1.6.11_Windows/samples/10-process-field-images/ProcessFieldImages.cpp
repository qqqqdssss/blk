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
void processFieldImages();
void getFieldImage(const Blk360G2_ImageHandle&);
Blk360G2_UUID doScan();
}

namespace
{
Blk360G2_SessionHandle session{Blk360G2_Handle_Null()};
Blk360G2_EventQueueHandle eventQueue{Blk360G2_Handle_Null()};
Blk360G2_MeasurementWorkflowHandle measurementWorkflow{Blk360G2_Handle_Null()};
Blk360G2_DataManipulationWorkflowHandle dataManipulationWorkflow{Blk360G2_Handle_Null()};
Blk360G2_ProcessingWorkflowHandle processingWorkflow{Blk360G2_Handle_Null()};
Blk360G2_SetupHandle setupHandle{Blk360G2_Handle_Null()};

auto onGetImageProgress = Blk360G2_SubscriptionHandle{Blk360G2_Handle_Null()};
auto onDownloadError = Blk360G2_SubscriptionHandle{Blk360G2_Handle_Null()};
}

int main()
{
    sample::init();

    const auto setupUuid = sample::doScan();
    sample::checkError();

    setupHandle = Blk360G2_DataManipulationWorkflow_GetSetupByUuid(dataManipulationWorkflow, setupUuid);
    sample::checkError();

    sample::processFieldImages();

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
    Blk360G2_Setup_Release(setupHandle);
    Blk360G2_ProcessingWorkflow_Release(processingWorkflow);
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

    eventQueue = Blk360G2_EventQueue_New();
    checkError();

    measurementWorkflow = Blk360G2_MeasurementWorkflow_Create(session);
    checkError();

    dataManipulationWorkflow = Blk360G2_DataManipulationWorkflow_Create(session);
    checkError();

    processingWorkflow = Blk360G2_ProcessingWorkflow_Create(session, Blk360G2_ProcessingParameters_New());
    checkError();
}

void getFieldImage(const Blk360G2_ImageHandle& imageHandle)
{
    Blk360G2_DataManipulationWorkflow_GetFieldImage(dataManipulationWorkflow, imageHandle);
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

        if (event.sender.handle == onGetImageProgress.handle && event.getImageProgress.progressStatus == Blk360G2_GetImageProgressStatus_Done)
        {
            break;
        }
        else if (event.sender.handle == onDownloadError.handle)
        {
            std::cerr << "Error getting field image: " << event.error.message << std::endl;
            cleanup();
            exit(EXIT_FAILURE);
        }
    }
    checkError();
}

void processFieldImages()
{
    // Subscribe to events
    onGetImageProgress = Blk360G2_DataManipulationWorkflow_OnGetImageProgress(dataManipulationWorkflow, eventQueue);
    checkError();
    onDownloadError = Blk360G2_DataManipulationWorkflow_OnError(dataManipulationWorkflow, eventQueue);
    checkError();

    // Process images
    const auto imageEnumeratorHandle = Blk360G2_DataManipulationWorkflow_ListImages(dataManipulationWorkflow, setupHandle);
    checkError();

    int imageIndex = 0;
    while (Blk360G2_ImageEnumerator_MoveNext(imageEnumeratorHandle))
    {
        checkError();

        const auto imageHandle = Blk360G2_ImageEnumerator_GetCurrent(imageEnumeratorHandle);
        checkError();
        const auto metadata = Blk360G2_Image_GetMetadata(imageHandle);
        checkError();

        if (metadata.imageType == Blk360G2_ImageType_LDR || metadata.imageType == Blk360G2_ImageType_HDR)
        {
            std::cout << "Downloading & Processing image " << imageIndex++ << "\n";
            getFieldImage(imageHandle);
        }
        else
        {
            Blk360G2_Image_Release(imageHandle);
            checkError();
            continue;
        }

        // tone mapping is an optional step, applicable only for HDR images
        if (metadata.imageType == Blk360G2_ImageType_HDR)
        {
            std::cout << "HDR image detected, performing tone mapping... " << std::endl;
            Blk360G2_ProcessingWorkflow_ToneMapHDRImage(processingWorkflow, imageHandle);
            checkError();
        }

        const auto dataSize = Blk360G2_Image_GetDataSizeInBytes(imageHandle);
        checkError();

        const auto dataPtr = Blk360G2_Image_GetData(imageHandle);
        checkError();

        const auto processedImageMetadata = Blk360G2_Image_GetMetadata(imageHandle);
        checkError();

        common::saveImageToFile(dataSize, dataPtr, processedImageMetadata, metadata);

        if (metadata.imageType == Blk360G2_ImageType_Raw)
        {
            const auto calibration = Blk360G2_DataManipulationWorkflow_GetImageCalibration(dataManipulationWorkflow, imageHandle, 1.0);
            checkError();

            common::writeCalibration(calibration, processedImageMetadata);
        }

        Blk360G2_Image_Release(imageHandle);
        checkError();
    }

    Blk360G2_ImageEnumerator_Release(imageEnumeratorHandle);
    checkError();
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
}
