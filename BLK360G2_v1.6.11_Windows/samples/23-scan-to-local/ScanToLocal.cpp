#include <BLK360G2.h>

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

namespace
{
struct Options
{
    std::string ip = "10.10.1.1";
    std::string output = "pointcloud.csv";
    std::string density = "low";
    std::string setupName = "SDK scan";
};

struct PolarPoint
{
    float horizontalAngle;
    float verticalAngle;
    float distance;
    float intensity;
};

static_assert(sizeof(PolarPoint) == 16, "Unexpected point layout");

bool isNull(Blk360G2_Handle handle)
{
    return handle == Blk360G2_Handle_Null();
}

void checkSdk(const char* operation)
{
    const auto error = Blk360G2_Api_GetLastError();
    if (error.code != Blk360G2_Error_Ok)
    {
        throw std::runtime_error(std::string(operation) + ": " + error.message);
    }
}

Options parseArguments(int argc, char** argv)
{
    Options options;
    for (int i = 1; i < argc; ++i)
    {
        const std::string argument = argv[i];
        auto value = [&]() -> std::string {
            if (++i >= argc)
                throw std::runtime_error("Missing value after " + argument);
            return argv[i];
        };

        if (argument == "--ip")
            options.ip = value();
        else if (argument == "--output")
            options.output = value();
        else if (argument == "--density")
            options.density = value();
        else if (argument == "--name")
            options.setupName = value();
        else if (argument == "--help" || argument == "-h")
        {
            std::cout
                << "Usage: BLK360G2Sample-ScanToLocal [options]\n\n"
                << "  --ip <address>       Scanner address (default: 10.10.1.1)\n"
                << "  --density <level>   ultralow, low, medium, or high (default: low)\n"
                << "  --output <file>     Output CSV path (default: pointcloud.csv)\n"
                << "  --name <text>       Name stored with the scan (default: SDK scan)\n";
            std::exit(EXIT_SUCCESS);
        }
        else
            throw std::runtime_error("Unknown argument: " + argument);
    }
    return options;
}

Blk360G2_PointCloudDensity_t parseDensity(const std::string& density)
{
    if (density == "ultralow") return Blk360G2_PointCloudDensity_Ultralow;
    if (density == "low") return Blk360G2_PointCloudDensity_Low;
    if (density == "medium") return Blk360G2_PointCloudDensity_Medium;
    if (density == "high") return Blk360G2_PointCloudDensity_High;
    throw std::runtime_error("Invalid density. Use ultralow, low, medium, or high.");
}

class ScanApplication
{
public:
    explicit ScanApplication(Options options) : options_(std::move(options)) {}

    ~ScanApplication()
    {
        if (!isNull(setup_.handle)) Blk360G2_Setup_Release(setup_);
        if (!isNull(processing_.handle)) Blk360G2_ProcessingWorkflow_Release(processing_);
        if (!isNull(data_.handle)) Blk360G2_DataManipulationWorkflow_Release(data_);
        if (!isNull(measurement_.handle)) Blk360G2_MeasurementWorkflow_Release(measurement_);
        if (!isNull(queue_.handle)) Blk360G2_EventQueue_Release(queue_);
        if (!isNull(session_.handle)) Blk360G2_Session_Release(session_);
        if (apiCreated_) Blk360G2_Api_Release();
    }

    void run()
    {
        initialize();
        const auto setupUuid = scan();
        savePointCloud(setupUuid);
    }

private:
    void initialize()
    {
        Blk360G2_Api_New(BLK360G2_LIBRARY_VERSION);
        checkSdk("Initialize SDK");
        apiCreated_ = true;

        std::cout << "Connecting to scanner at " << options_.ip << " ...\n";
        session_ = Blk360G2_Session_New_Default(options_.ip.c_str());
        checkSdk("Connect to scanner");

        if (!Blk360G2_Session_IsConnected(session_))
        {
            checkSdk("Read connection state");
            throw std::runtime_error("The scanner is not connected.");
        }
        checkSdk("Read connection state");

        queue_ = Blk360G2_EventQueue_New();
        checkSdk("Create event queue");
        measurement_ = Blk360G2_MeasurementWorkflow_Create(session_);
        checkSdk("Create measurement workflow");
        data_ = Blk360G2_DataManipulationWorkflow_Create(session_);
        checkSdk("Create data workflow");
        processing_ = Blk360G2_ProcessingWorkflow_Create(session_, Blk360G2_ProcessingParameters_New());
        checkSdk("Create processing workflow");

        std::cout << "Connected.\n";
    }

    Blk360G2_UUID scan()
    {
        const auto onError = Blk360G2_MeasurementWorkflow_OnError(measurement_, queue_);
        checkSdk("Subscribe to measurement errors");
        const auto onProgress = Blk360G2_MeasurementWorkflow_OnMeasurementProgress(measurement_, queue_);
        checkSdk("Subscribe to measurement progress");

        auto parameters = Blk360G2_MeasurementParameters_New();
        parameters.scanConfig.density = parseDensity(options_.density);
        parameters.enablePointCloud = true;
        parameters.enableImages = false;
        parameters.visConfig.visMode = Blk360G2_VisMode_Disabled;

        std::cout << "Starting scan (density: " << options_.density << ") ...\n";
        Blk360G2_MeasurementWorkflow_Start(measurement_, parameters, options_.setupName.c_str());
        checkSdk("Start scan");

        Blk360G2_UUID setupUuid{};
        bool completed = false;
        while (!completed)
        {
            if (!Blk360G2_EventQueue_Wait(queue_, 30000))
                checkSdk("Wait for measurement event");
            if (Blk360G2_EventQueue_IsEmpty(queue_))
                throw std::runtime_error("No scanner event received for 30 seconds.");
            checkSdk("Inspect measurement event queue");

            const auto event = Blk360G2_EventQueue_Pop(queue_);
            checkSdk("Read measurement event");

            if (event.sender.handle == onError.handle)
                throw std::runtime_error(std::string("Scan failed: ") + event.error.message);
            if (event.sender.handle == onProgress.handle)
            {
                setupUuid = event.measurementProgress.setupUuid;
                std::cout << "\rScanning: " << std::setw(3)
                          << event.measurementProgress.progress << "%" << std::flush;
                completed = event.measurementProgress.progress == 100u;
            }
        }

        Blk360G2_Subscription_Release(onProgress);
        Blk360G2_Subscription_Release(onError);
        std::cout << "\nScan completed. Setup UUID: "
                  << Blk360G2_UUID_Serialize(setupUuid).uuid << "\n";
        checkSdk("Format setup UUID");
        return setupUuid;
    }

    std::uint64_t writeChunk(std::ofstream& output, Blk360G2_PointCloudChunkHandle chunk)
    {
        const char* bytes = Blk360G2_PointCloudChunk_GetData(chunk);
        checkSdk("Read point-cloud chunk");
        const auto byteCount = Blk360G2_PointCloudChunk_GetDataSizeInBytes(chunk);
        checkSdk("Read point-cloud chunk size");

        const auto pointCount = byteCount / sizeof(PolarPoint);
        const auto* points = reinterpret_cast<const PolarPoint*>(bytes);
        std::uint64_t written = 0;
        for (std::uint64_t i = 0; i < pointCount; ++i)
        {
            const auto& point = points[i];
            const bool invalid = std::abs(point.horizontalAngle) <= std::numeric_limits<float>::epsilon()
                && std::abs(point.verticalAngle) <= std::numeric_limits<float>::epsilon()
                && std::abs(point.distance) <= std::numeric_limits<float>::epsilon()
                && std::abs(point.intensity) <= std::numeric_limits<float>::epsilon();
            if (invalid) continue;

            const float x = -point.distance * std::sin(point.verticalAngle) * std::sin(point.horizontalAngle);
            const float y = -point.distance * std::cos(point.verticalAngle);
            const float z = -point.distance * std::sin(point.verticalAngle) * std::cos(point.horizontalAngle);
            output << x << ',' << y << ',' << z << ',' << point.intensity << '\n';
            ++written;
        }

        Blk360G2_PointCloudChunk_Release(chunk);
        checkSdk("Release point-cloud chunk");
        return written;
    }

    void savePointCloud(Blk360G2_UUID setupUuid)
    {
        setup_ = Blk360G2_DataManipulationWorkflow_GetSetupByUuid(data_, setupUuid);
        checkSdk("Open completed scan");

        const std::filesystem::path outputPath(options_.output);
        if (outputPath.has_parent_path())
            std::filesystem::create_directories(outputPath.parent_path());
        std::ofstream output(outputPath, std::ios::out | std::ios::trunc);
        if (!output)
            throw std::runtime_error("Cannot create output file: " + outputPath.string());
        output << "x,y,z,intensity\n" << std::setprecision(9);

        const auto onDataError = Blk360G2_DataManipulationWorkflow_OnError(data_, queue_);
        checkSdk("Subscribe to download errors");
        const auto onDownload = Blk360G2_DataManipulationWorkflow_OnPointCloudDownloadProgress(data_, queue_);
        checkSdk("Subscribe to download progress");
        const auto onProcessError = Blk360G2_ProcessingWorkflow_OnPointCloudProcessError(processing_, queue_);
        checkSdk("Subscribe to processing errors");
        const auto onProcess = Blk360G2_ProcessingWorkflow_OnPointCloudProcessProgress(processing_, queue_);
        checkSdk("Subscribe to processing progress");
        const auto onChunk = Blk360G2_ProcessingWorkflow_OnPointCloudChunkAvailable(processing_, queue_);
        checkSdk("Subscribe to point-cloud chunks");

        std::cout << "Downloading and converting point cloud ...\n";
        Blk360G2_DataManipulationWorkflow_DownloadPointCloud(data_, setup_);
        checkSdk("Download point cloud");
        Blk360G2_ProcessingWorkflow_ProcessPointCloud(processing_, setup_);
        checkSdk("Process point cloud");

        std::uint64_t pointsWritten = 0;
        bool completed = false;
        while (!completed)
        {
            if (!Blk360G2_EventQueue_Wait(queue_, 120000))
                checkSdk("Wait for point-cloud event");
            if (Blk360G2_EventQueue_IsEmpty(queue_))
                throw std::runtime_error("No point-cloud event received for 120 seconds.");
            checkSdk("Inspect point-cloud event queue");

            const auto event = Blk360G2_EventQueue_Pop(queue_);
            checkSdk("Read point-cloud event");
            if (event.sender.handle == onDataError.handle || event.sender.handle == onProcessError.handle)
                throw std::runtime_error(std::string("Point-cloud transfer failed: ") + event.error.message);
            if (event.sender.handle == onChunk.handle)
                pointsWritten += writeChunk(output, event.pointCloudChunkAvailable.handle);
            else if (event.sender.handle == onDownload.handle)
            {
                const auto& progress = event.pointCloudDownloadProgress;
                if (progress.totalSize > 0)
                    std::cout << "\rDownload: " << (progress.downloadedSize * 100 / progress.totalSize)
                              << "%   " << std::flush;
            }
            else if (event.sender.handle == onProcess.handle)
            {
                completed = event.pointCloudProcessProgress.progress == 100u;
                std::cout << "\rProcessing: " << std::setw(3)
                          << event.pointCloudProcessProgress.progress << "%" << std::flush;
            }
        }

        output.flush();
        if (!output)
            throw std::runtime_error("Failed while writing output file: " + outputPath.string());

        Blk360G2_Subscription_Release(onChunk);
        Blk360G2_Subscription_Release(onProcess);
        Blk360G2_Subscription_Release(onProcessError);
        Blk360G2_Subscription_Release(onDownload);
        Blk360G2_Subscription_Release(onDataError);

        std::cout << "\nSaved " << pointsWritten << " points to:\n"
                  << std::filesystem::absolute(outputPath).string() << "\n";
    }

    Options options_;
    bool apiCreated_ = false;
    Blk360G2_SessionHandle session_{0};
    Blk360G2_EventQueueHandle queue_{0};
    Blk360G2_MeasurementWorkflowHandle measurement_{0};
    Blk360G2_DataManipulationWorkflowHandle data_{0};
    Blk360G2_ProcessingWorkflowHandle processing_{0};
    Blk360G2_SetupHandle setup_{0};
};
}

int main(int argc, char** argv)
{
    try
    {
        ScanApplication application(parseArguments(argc, argv));
        application.run();
        return EXIT_SUCCESS;
    }
    catch (const std::exception& error)
    {
        std::cerr << "\nError: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
