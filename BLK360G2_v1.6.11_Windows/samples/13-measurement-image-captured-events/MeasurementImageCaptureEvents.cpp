#include "ImageUtils.hpp"
#include "PrintUtils.hpp"
#include <BLK360G2.h>

#include <cassert>
#include <cstdlib>

#include <iostream>
#include <sstream>

#include <algorithm>
#include <optional>
#include <vector>

namespace sample
{
void checkError();
void init();
void cleanup();
void doScan();

int getNewImageId();

void handleImageCaptured(const Blk360G2_ImageCapturedEvent& event);
void handleGetFieldImage(const Blk360G2_GetImageProgressEvent& event);
}

namespace
{
Blk360G2_SessionHandle session{Blk360G2_Handle_Null()};
Blk360G2_MeasurementWorkflowHandle measurementWorkflow{Blk360G2_Handle_Null()};
Blk360G2_DataManipulationWorkflowHandle dataManipulationWorkflow{Blk360G2_Handle_Null()};
Blk360G2_EventQueueHandle queue{Blk360G2_Handle_Null()};

Blk360G2_SetupHandle setupHandle{Blk360G2_Handle_Null()};

int imageCounter{};
std::vector<std::pair<Blk360G2_ImageHandle, int>> downloadingImages;
}

int main()
{
    sample::init();

    sample::doScan();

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

    dataManipulationWorkflow = Blk360G2_DataManipulationWorkflow_Create(session);
    checkError();

    measurementWorkflow = Blk360G2_MeasurementWorkflow_Create(session);
    checkError();

    queue = Blk360G2_EventQueue_New();
    checkError();
}

void cleanup()
{
    for (const auto& image : downloadingImages)
    {
        Blk360G2_Image_Release(image.first);
    }

    Blk360G2_Setup_Release(setupHandle);
    Blk360G2_EventQueue_Release(queue);
    Blk360G2_MeasurementWorkflow_Release(measurementWorkflow);
    Blk360G2_DataManipulationWorkflow_Release(dataManipulationWorkflow);
    Blk360G2_Session_Release(session);
    Blk360G2_Api_Release();
}

int getNewImageId()
{
    return ++imageCounter;
}

void handleImageCaptured(const Blk360G2_ImageCapturedEvent& event)
{
    if (event.imageMetadata.imageType != Blk360G2_ImageType_HDR
        && event.imageMetadata.imageType != Blk360G2_ImageType_LDR)
    {
        // Invalid image type for field workflow
        return;
    }

    std::cout << "Handling captured image: " << Blk360G2_UUID_Serialize(event.imageMetadata.uuid).uuid << '\n';

    if (Blk360G2_Handle_IsNull(setupHandle.handle))
    {
        setupHandle = Blk360G2_DataManipulationWorkflow_GetSetupByUuid(dataManipulationWorkflow, event.setupUuid);
        checkError();
    }

    const auto imageHandle = Blk360G2_DataManipulationWorkflow_GetImageByMetadata(dataManipulationWorkflow, setupHandle, event.imageMetadata);
    checkError();

    Blk360G2_DataManipulationWorkflow_GetFieldImage(dataManipulationWorkflow, imageHandle);
    checkError();

    const int newId = getNewImageId();
    downloadingImages.emplace_back(imageHandle, newId);
    std::cout << "Image " << newId << " download started.\n";
}

void handleGetFieldImage(const Blk360G2_GetImageProgressEvent& event)
{
    const auto downloadingImage = std::find_if(downloadingImages.begin(), downloadingImages.end(),
        [&event](const auto& pair) {
            return pair.first.handle == event.imageHandle.handle;
        });

    if (event.progressStatus == Blk360G2_GetImageProgressStatus_Done)
    {
        std::cout << "Image " << downloadingImage->second << " finished downloading and processing.\n";
        const auto metadata = Blk360G2_Image_GetMetadata(downloadingImage->first);
        checkError();

        const auto dataSize = Blk360G2_Image_GetDataSizeInBytes(downloadingImage->first);
        checkError();

        const auto* dataPtr = Blk360G2_Image_GetData(downloadingImage->first);
        checkError();

        common::saveImageToFile(dataSize, dataPtr, metadata);

        Blk360G2_Image_Release(downloadingImage->first);
        downloadingImages.erase(downloadingImage);
    }
    else
    {
        std::cout << "Image " << downloadingImage->second << " " << common::strGetImageStatus(event.progressStatus) << " in progress - " << event.progress << "%\n";
    }
}

void doScan()
{
    const auto errorSubscription = Blk360G2_MeasurementWorkflow_OnError(measurementWorkflow, queue);
    checkError();
    const auto progressSubscription = Blk360G2_MeasurementWorkflow_OnMeasurementProgress(measurementWorkflow, queue);
    checkError();
    const auto imageCapturedSubscription = Blk360G2_MeasurementWorkflow_OnImageCapture(measurementWorkflow, queue);
    checkError();
    const auto getImageProgressSubscription = Blk360G2_DataManipulationWorkflow_OnGetImageProgress(dataManipulationWorkflow, queue);
    checkError();

    auto parameters = Blk360G2_MeasurementParameters_New();
    parameters.scanConfig.density = Blk360G2_PointCloudDensity_Ultralow;
    parameters.imagingConfig.imagingMode = Blk360G2_ImagingMode_HDR;
    parameters.visConfig.visMode = Blk360G2_VisMode_Disabled;

    Blk360G2_MeasurementWorkflow_Start(measurementWorkflow, parameters, nullptr);
    checkError();
    std::cout << "Started measurement" << std::endl;

    bool measurementFinished{false};

    while (Blk360G2_EventQueue_Wait(queue, 500000))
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
                measurementFinished = true;
                std::cout << "Measurement finished successfully!" << std::endl;
            }
        }
        else if (event.sender.handle == imageCapturedSubscription.handle)
        {
            handleImageCaptured(event.imageCaptured);
        }
        else if (event.sender.handle == getImageProgressSubscription.handle)
        {
            handleGetFieldImage(event.getImageProgress);
        }
        else
        {
            std::cerr << "Received an unexpected event" << std::endl;
            break;
        }

        if (measurementFinished && downloadingImages.empty())
        {
            std::cout << "Measurement and image download finished.\n";
            break;
        }
    }
}
}
