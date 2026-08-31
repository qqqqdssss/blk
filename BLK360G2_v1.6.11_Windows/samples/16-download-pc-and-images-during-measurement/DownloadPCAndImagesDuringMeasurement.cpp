#include "ImageUtils.hpp"
#include "PointcloudUtils.hpp"
#include "PrintUtils.hpp"
#include <BLK360G2.h>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <vector>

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
auto onSetupStarted = Blk360G2_SubscriptionHandle{Blk360G2_Handle_Null()};
auto onDataManipulationWorkflowError = Blk360G2_SubscriptionHandle{Blk360G2_Handle_Null()};
auto onPointCloudDownloadProgress = Blk360G2_SubscriptionHandle{Blk360G2_Handle_Null()};
auto onPointCloudChunk = Blk360G2_SubscriptionHandle{Blk360G2_Handle_Null()};
auto onPointCloudProcessProgress = Blk360G2_SubscriptionHandle{Blk360G2_Handle_Null()};
auto onPointCloudProcessError = Blk360G2_SubscriptionHandle{Blk360G2_Handle_Null()};
auto imageCapturedSubscription = Blk360G2_SubscriptionHandle{Blk360G2_Handle_Null()};
auto getImageProgressSubscription = Blk360G2_SubscriptionHandle{Blk360G2_Handle_Null()};

int imageCounter = 0;
std::vector<std::pair<Blk360G2_ImageHandle, int>> downloadingImages;

bool isSubscription(const Blk360G2_Event& event, const Blk360G2_SubscriptionHandle sub)
{
    return event.sender.handle == sub.handle;
}
}

namespace sample
{
void init();
void startMeasurement();
void handleScanEvents();
void checkError();
void cleanup();
int getNewImageId();
void handleChunk(std::ofstream& outFile, const Blk360G2_PointCloudChunkAvailableEvent&);
void handleImageCaptured(const Blk360G2_ImageCapturedEvent& event);
void handleGetFieldImage(const Blk360G2_GetImageProgressEvent& event);
}

int main()
{
    sample::init();
    sample::startMeasurement();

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

    onSetupStarted = Blk360G2_MeasurementWorkflow_OnSetupStarted(measurementWorkflow, queue);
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

    imageCapturedSubscription = Blk360G2_MeasurementWorkflow_OnImageCapture(measurementWorkflow, queue);
    checkError();

    getImageProgressSubscription = Blk360G2_DataManipulationWorkflow_OnGetImageProgress(dataManipulationWorkflow, queue);
    checkError();
}

void startMeasurement()
{
    auto parameters = Blk360G2_MeasurementParameters_New();
    parameters.scanConfig.density = Blk360G2_PointCloudDensity_Ultralow;
    parameters.enablePointCloud = true;
    parameters.enableImages = true;
    parameters.imagingConfig.imagingMode = Blk360G2_ImagingMode_LDR;
    parameters.visConfig.visMode = Blk360G2_VisMode_Disabled;

    Blk360G2_MeasurementWorkflow_Start(measurementWorkflow, parameters, nullptr);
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
    for (auto [handle, _] : downloadingImages)
    {
        Blk360G2_Image_Release(handle);
    }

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

    bool measurementFinished{false};
    bool pcProcessingFinished{false};
    bool downloadStarted{false};
    while (Blk360G2_EventQueue_Wait(queue, 90000))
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
                pcProcessingFinished = true;
            }
        }
        else if (isSubscription(event, onPointCloudChunk))
        {
            handleChunk(outFile, event.pointCloudChunkAvailable);
        }
        else if (isSubscription(event, onSetupStarted))
        {
            setup = Blk360G2_DataManipulationWorkflow_GetSetupByUuid(dataManipulationWorkflow, event.setupStarted.setupUuid);
            checkError();
        }
        else if (isSubscription(event, onMeasurementProgress))
        {
            common::print(event.measurementProgress);

            if (!downloadStarted)
            {
                Blk360G2_DataManipulationWorkflow_Setup_RefreshMetadata(dataManipulationWorkflow, setup);
                checkError();

                const auto setupMetadata = Blk360G2_Setup_GetMetadata(setup);
                checkError();

                if (setupMetadata.scanRaster.horizontal != 0 && setupMetadata.scanRaster.vertical != 0)
                {
                    downloadStarted = true;

                    Blk360G2_DataManipulationWorkflow_DownloadPointCloud(dataManipulationWorkflow, setup);
                    checkError();

                    Blk360G2_ProcessingWorkflow_ProcessPointCloud(processingWorkflow, setup);
                    checkError();
                }
            }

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
            std::cerr << "Unexpected event.\n";
        }

        if (measurementFinished && pcProcessingFinished && downloadingImages.empty())
        {
            std::cout << "Measurement, image and pointcloud processing finished.\n";
            break;
        }
    }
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

    if (Blk360G2_Handle_IsNull(setup.handle))
    {
        setup = Blk360G2_DataManipulationWorkflow_GetSetupByUuid(dataManipulationWorkflow, event.setupUuid);
        checkError();
    }

    const auto imageHandle = Blk360G2_DataManipulationWorkflow_GetImageByMetadata(dataManipulationWorkflow, setup, event.imageMetadata);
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

    if (event.progressStatus == Blk360G2_GetImageProgressStatus_Downloading)
    {
        std::cout << "Image " << downloadingImage->second << " download progress " << event.progress << std::endl;
    }
    if (event.progressStatus == Blk360G2_GetImageProgressStatus_Processing)
    {
        std::cout << "Image " << downloadingImage->second << " processing progress " << event.progress << std::endl;
    }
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
}
