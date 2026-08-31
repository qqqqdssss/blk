#include "ImageUtils.hpp"
#include "PointcloudUtils.hpp"
#include "PrintUtils.hpp"
#include <BLK360G2.h>

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <vector>

namespace sample
{
void checkError();
void init();
void cleanup();
void processFieldImages();
void processOfficeImages();
void getFieldImage(const Blk360G2_ImageHandle&);
void stitchPanorama();
void downloadAndProcessPointCloud();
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
std::vector<Blk360G2_ImageHandle> images{Blk360G2_Handle_Null()};
Blk360G2_StitcherHandle stitcherHandle{Blk360G2_Handle_Null()};
Blk360G2_ImageHandle panoramaHandle{Blk360G2_Handle_Null()};
Blk360G2_PointCloudColorizerHandle pcColorizerHandle{Blk360G2_Handle_Null()};

Blk360G2_SubscriptionHandle onGetImageProgress{Blk360G2_Handle_Null()};
Blk360G2_SubscriptionHandle onDownloadError{Blk360G2_Handle_Null()};
}

int main()
{
    sample::init();

    const auto setupUuid = sample::doScan();
    sample::checkError();

    setupHandle = Blk360G2_DataManipulationWorkflow_GetSetupByUuid(dataManipulationWorkflow, setupUuid);
    sample::checkError();

#if 0
    sample::processFieldImages();
#else
    sample::processOfficeImages();
#endif

    // tone mapping is an optional step, applicable only for HDR images
    // it is used here to not overflow converting point color to uint8 (convertColorComponent)
    for (const auto& image : images)
    {
        const auto metadata = Blk360G2_Image_GetMetadata(image);
        sample::checkError();

        if (metadata.imageType == Blk360G2_ImageType_HDR)
        {
            Blk360G2_ProcessingWorkflow_ToneMapHDRImage(processingWorkflow, image);
            sample::checkError();
        }
    }

    sample::stitchPanorama();

    Blk360G2_Stitcher_Release(stitcherHandle);
    for (const auto& image : images)
    {
        Blk360G2_Image_Release(image);
    }

    pcColorizerHandle = Blk360G2_PointCloudColorizer_Create();
    sample::checkError();

    Blk360G2_PointCloudColorizer_SetPanorama(pcColorizerHandle, panoramaHandle);
    sample::checkError();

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

void cleanup()
{
    Blk360G2_Image_Release(panoramaHandle);
    Blk360G2_PointCloudColorizer_Release(pcColorizerHandle);
    Blk360G2_Stitcher_Release(stitcherHandle);

    for (const auto& image : images)
    {
        Blk360G2_Image_Release(image);
    }

    Blk360G2_EventQueue_Release(eventQueue);
    Blk360G2_Setup_Release(setupHandle);
    Blk360G2_ProcessingWorkflow_Release(processingWorkflow);
    Blk360G2_DataManipulationWorkflow_Release(dataManipulationWorkflow);
    Blk360G2_MeasurementWorkflow_Release(measurementWorkflow);
    Blk360G2_Session_Release(session);
    Blk360G2_Api_Release();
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

void stitchPanorama()
{
    // Subscribe to events
    const auto onStitchingProgress = Blk360G2_ProcessingWorkflow_OnStitchingProgress(processingWorkflow, eventQueue);
    checkError();
    const auto onStitchingError = Blk360G2_ProcessingWorkflow_OnStitchingError(processingWorkflow, eventQueue);
    checkError();

    // create stitcher
    stitcherHandle = Blk360G2_Stitcher_New(processingWorkflow, dataManipulationWorkflow, setupHandle);
    checkError();

    // add images to stitcher
    for (const auto& image : images)
    {
        Blk360G2_Stitcher_AddImage(stitcherHandle, image);
        checkError();
    }

    // execute the stitching
    Blk360G2_Stitcher_Execute(stitcherHandle);
    checkError();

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

        if (event.sender.handle == onStitchingProgress.handle)
        {
            common::print(event.stitchingProgress);

            if (event.stitchingProgress.progress == 100)
            {
                break;
            }
        }
        else if (event.sender.handle == onStitchingError.handle)
        {
            common::print(event.error);
            break;
        }
        else
        {
            std::cerr << "Received an unexpected event" << std::endl;
            break;
        }
    }

    panoramaHandle = Blk360G2_Stitcher_GetPanorama(stitcherHandle);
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
            continue;
        }

        images.push_back(imageHandle);
    }

    Blk360G2_ImageEnumerator_Release(imageEnumeratorHandle);
    checkError();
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

            images.push_back(event.imageReady.imageHandle);
        }
        checkError();
    }
}

void handleChunk(std::ofstream& outFile, const Blk360G2_PointCloudChunkAvailableEvent& chunk)
{
    const auto colorChunk = Blk360G2_PointCloudColorizer_ColorizeChunk(processingWorkflow, pcColorizerHandle, chunk.handle);
    checkError();

    const char* chunkData = Blk360G2_PointCloudChunk_GetData(chunk.handle);
    checkError();

    const auto chunkSize = Blk360G2_PointCloudChunk_GetDataSizeInBytes(chunk.handle);
    checkError();

    const char* colorData = Blk360G2_PointCloudColorChunk_GetData(colorChunk);
    checkError();

    const auto colorSize = Blk360G2_PointCloudColorChunk_GetDataSizeInBytes(colorChunk);
    checkError();

    common::writeChunk(outFile, chunkData, chunkSize, colorData, colorSize);

    Blk360G2_PointCloudColorChunk_Release(colorChunk);
    Blk360G2_PointCloudChunk_Release(chunk.handle);
}

void downloadAndProcessPointCloud()
{
    // Initiate download
    const auto dataManipulationOnError = Blk360G2_DataManipulationWorkflow_OnError(dataManipulationWorkflow, eventQueue);
    checkError();

    const auto onDownloadProgress = Blk360G2_DataManipulationWorkflow_OnPointCloudDownloadProgress(dataManipulationWorkflow, eventQueue);
    checkError();

    Blk360G2_DataManipulationWorkflow_DownloadPointCloud(dataManipulationWorkflow, setupHandle);
    checkError();

    const auto pointCloudChunkAvailable = Blk360G2_ProcessingWorkflow_OnPointCloudChunkAvailable(processingWorkflow, eventQueue);
    checkError();

    const auto pointCloudProgress = Blk360G2_ProcessingWorkflow_OnPointCloudProcessProgress(processingWorkflow, eventQueue);
    checkError();

    const auto pointCloudError = Blk360G2_ProcessingWorkflow_OnPointCloudProcessError(processingWorkflow, eventQueue);
    checkError();

    Blk360G2_ProcessingWorkflow_ProcessPointCloud(processingWorkflow, setupHandle);
    checkError();

    // Prepare output file
    std::ofstream outFile("color-pc.csv");
    if (!outFile.is_open())
    {
        std::cerr << "Could not create output file.\n";
        cleanup();
        exit(EXIT_FAILURE);
    }

    outFile << "x;y;z;r;g;b\n";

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

Blk360G2_UUID doScan()
{
    auto parameters = Blk360G2_MeasurementParameters_New();
    parameters.scanConfig.density = Blk360G2_PointCloudDensity_Medium;
    parameters.imagingConfig.imagingMode = Blk360G2_ImagingMode_LDR;
    parameters.enablePointCloud = true;
    parameters.enableImages = true;
    parameters.visConfig.visMode = Blk360G2_VisMode_Disabled;

    const auto onError = Blk360G2_MeasurementWorkflow_OnError(measurementWorkflow, eventQueue);
    checkError();
    const auto onProgress = Blk360G2_MeasurementWorkflow_OnMeasurementProgress(measurementWorkflow, eventQueue);
    checkError();
    const auto onSetupStarted = Blk360G2_MeasurementWorkflow_OnSetupStarted(measurementWorkflow, eventQueue);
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

        if (event.sender.handle == onSetupStarted.handle)
        {
            newSetupUuid = event.setupStarted.setupUuid;
            common::print(event.setupStarted);
        }
        else if (event.sender.handle == onError.handle)
        {
            common::print(event.error);
            break;
        }
        else if (event.sender.handle == onProgress.handle)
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
