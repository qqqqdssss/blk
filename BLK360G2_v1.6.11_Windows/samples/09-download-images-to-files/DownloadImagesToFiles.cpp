#include "ImageUtils.hpp"
#include "PrintUtils.hpp"
#include <BLK360G2.h>

#include <cmath>
#include <iomanip>
#include <iostream>
#include <string>

namespace sample
{
void checkError();
void cleanup();
void init();
void downloadSetupImagesToFiles(const Blk360G2_SetupHandle&);
void downloadImageToFile(bool, const Blk360G2_ImageHandle&, unsigned);
void waitForImageDownload(int);
Blk360G2_UUID doScan();

template<size_t Size>
std::ostream& operator<<(std::ostream& os, const double (&matrix)[Size]);
std::string convert(Blk360G2_MeasurementAccuracy in);
}

namespace
{
Blk360G2_SessionHandle session{Blk360G2_Handle_Null()};
Blk360G2_MeasurementWorkflowHandle measurementWorkflow{Blk360G2_Handle_Null()};
Blk360G2_DataManipulationWorkflowHandle dataManipulationWorkflow{Blk360G2_Handle_Null()};
Blk360G2_EventQueueHandle eventQueue{Blk360G2_Handle_Null()};
Blk360G2_SubscriptionHandle onDownloadSubscription{Blk360G2_Handle_Null()};
}

int main()
{
    sample::init();

    const auto setupUuid = sample::doScan();
    sample::checkError();

    const auto setupHandle = Blk360G2_DataManipulationWorkflow_GetSetupByUuid(dataManipulationWorkflow, setupUuid);
    sample::checkError();

    sample::downloadSetupImagesToFiles(setupHandle);

    Blk360G2_Setup_Release(setupHandle);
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
    Blk360G2_MeasurementWorkflow_Release(measurementWorkflow);
    Blk360G2_DataManipulationWorkflow_Release(dataManipulationWorkflow);
    Blk360G2_Session_Release(session);
    Blk360G2_Api_Release();
}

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

    eventQueue = Blk360G2_EventQueue_New();
    checkError();

    onDownloadSubscription = Blk360G2_DataManipulationWorkflow_OnImageDownloadProgress(dataManipulationWorkflow, eventQueue);
    checkError();
}

Blk360G2_UUID doScan()
{
    auto parameters = Blk360G2_MeasurementParameters_New();
    parameters.scanConfig.density = Blk360G2_PointCloudDensity_Ultralow;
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

void downloadSetupImagesToFiles(const Blk360G2_SetupHandle& setupHandle)
{
    const auto setupMetadata = Blk360G2_Setup_GetMetadata(setupHandle);
    checkError();

    const auto imageEnumeratorHandle = Blk360G2_DataManipulationWorkflow_ListImages(dataManipulationWorkflow, setupHandle);
    checkError();

    unsigned imageCounter = 0;
    while (imageEnumeratorHandle.handle && Blk360G2_ImageEnumerator_MoveNext(imageEnumeratorHandle))
    {
        checkError();
        const auto imageHandle = Blk360G2_ImageEnumerator_GetCurrent(imageEnumeratorHandle);
        checkError();

        ++imageCounter;

        const auto isHdr = setupMetadata.imagingMode == Blk360G2_ImagingMode_HDR;

        downloadImageToFile(isHdr, imageHandle, imageCounter);

        Blk360G2_Image_Release(imageHandle);
        checkError();
    }
    if (imageEnumeratorHandle.handle)
    {
        Blk360G2_ImageEnumerator_Release(imageEnumeratorHandle);
        checkError();
    }
}

void downloadImageToFile(bool isHdr, const Blk360G2_ImageHandle& imageHandle, unsigned imageCounter)
{
    Blk360G2_DataManipulationWorkflow_DownloadImage(dataManipulationWorkflow, imageHandle);
    checkError();

    waitForImageDownload(5000);

    const auto metadata = Blk360G2_Image_GetMetadata(imageHandle);
    checkError();

    if (metadata.imageType == Blk360G2_ImageType_Raw && isHdr)
    {
        const auto bracketEnumerator = Blk360G2_Image_GetHdrImageBrackets(imageHandle);
        checkError();

        unsigned bracketCounter = 0;

        while (Blk360G2_ImageEnumerator_MoveNext(bracketEnumerator))
        {
            checkError();
            const auto bracketHandle = Blk360G2_ImageEnumerator_GetCurrent(bracketEnumerator);
            checkError();
            const auto bracketMetadata = Blk360G2_Image_GetMetadata(bracketHandle);
            checkError();

            ++bracketCounter;

            const auto dataSize = Blk360G2_Image_GetDataSizeInBytes(bracketHandle);
            checkError();
            const auto dataPtr = Blk360G2_Image_GetData(bracketHandle);
            checkError();

            common::saveHdrBracketToFile(dataSize, dataPtr, bracketMetadata, imageCounter, bracketCounter);

            Blk360G2_Image_Release(bracketHandle);
            checkError();
        }

        Blk360G2_ImageEnumerator_Release(bracketEnumerator);
        checkError();
    }
    else
    {
        const auto dataSize = Blk360G2_Image_GetDataSizeInBytes(imageHandle);
        checkError();
        const auto dataPtr = Blk360G2_Image_GetData(imageHandle);
        checkError();

        common::saveImageToFile(dataSize, dataPtr, metadata, "Image_" + std::to_string(imageCounter));
    }
}

void waitForImageDownload(int timeout)
{
    while (Blk360G2_EventQueue_Wait(eventQueue, timeout))
    {
        checkError();

        if (Blk360G2_EventQueue_IsEmpty(eventQueue))
        {
            checkError();
            std::cout << "Event queue timeout.\n";
            exit(EXIT_FAILURE);
        }

        const auto event = Blk360G2_EventQueue_Pop(eventQueue);
        checkError();

        if (event.sender.handle == onDownloadSubscription.handle && event.imageDownloadProgress.progress == 100)
        {
            break;
        }
    }
}
}
