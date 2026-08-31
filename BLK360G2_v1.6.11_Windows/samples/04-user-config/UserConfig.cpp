#include <BLK360G2.h>

#include <cstdlib>
#include <iostream>

namespace sample
{
void checkError();
void cleanup();
void init();
void printButtonConfig(const Blk360G2_ButtonPressConfig& buttonConfig);
const char* strImagingMode(Blk360G2_ImagingMode_t imagingMode);
const char* strPointCloudDensity(Blk360G2_PointCloudDensity_t density);
const char* strOptionStateId(Blk360G2_OptionStateId_t state);
}

namespace
{
Blk360G2_SessionHandle session{Blk360G2_Handle_Null()};
Blk360G2_DeviceConfigWorkflowHandle deviceConfigWorkflow{Blk360G2_Handle_Null()};
}

int main()
{
    sample::init();

    // Get current button config
    auto currentButtonConfig = Blk360G2_DeviceConfigWorkflow_GetButtonPressConfig(deviceConfigWorkflow);
    sample::checkError();

    std::cout << "Current button config: " << std::endl;
    sample::printButtonConfig(currentButtonConfig);

    // Set new button config
    auto newConfig = Blk360G2_ButtonPressConfig_GetDefault();
    sample::checkError();

    newConfig.selfTimer = 123;
    newConfig.measurementParameters.scanConfig.density = Blk360G2_PointCloudDensity_Medium;
    newConfig.measurementParameters.enablePointCloud = true;
    newConfig.measurementParameters.enableImages = false;

    Blk360G2_DeviceConfigWorkflow_SetButtonPressConfig(deviceConfigWorkflow, newConfig);
    sample::checkError();

    currentButtonConfig = Blk360G2_DeviceConfigWorkflow_GetButtonPressConfig(deviceConfigWorkflow);
    sample::checkError();

    std::cout << "After setting new button config: " << std::endl;
    sample::printButtonConfig(currentButtonConfig);

    // Reset button config
    Blk360G2_DeviceConfigWorkflow_ResetButtonPressConfig(deviceConfigWorkflow);
    sample::checkError();

    currentButtonConfig = Blk360G2_DeviceConfigWorkflow_GetButtonPressConfig(deviceConfigWorkflow);
    sample::checkError();

    std::cout << "After reset button config: " << std::endl;
    sample::printButtonConfig(currentButtonConfig);

    // Enable eco mode
    auto optionState = Blk360G2_OptionState_GetDefault();
    optionState.state = Blk360G2_OptionStateId_Enabled;
    Blk360G2_DeviceConfigWorkflow_SetOptionState(deviceConfigWorkflow, Blk360G2_SwitchableOptionId_EcoMode, optionState);
    sample::checkError();

    // Get eco mode state
    const auto state = Blk360G2_DeviceConfigWorkflow_GetOptionState(deviceConfigWorkflow, Blk360G2_SwitchableOptionId_EcoMode);
    std::cout << "Eco Mode: " << sample::strOptionStateId(state.state) << "\n";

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
    Blk360G2_DeviceConfigWorkflow_Release(deviceConfigWorkflow);
    Blk360G2_Session_Release(session);
    Blk360G2_Api_Release();
}

void init()
{
    Blk360G2_Api_New(BLK360G2_LIBRARY_VERSION);
    checkError();

    session = Blk360G2_Session_New_Default("10.10.1.1");
    checkError();

    deviceConfigWorkflow = Blk360G2_DeviceConfigWorkflow_Create(session);
    checkError();
}

void printButtonConfig(const Blk360G2_ButtonPressConfig& buttonConfig)
{
    std::cout << "Button config: "
              << "\n\t- Timer: " << buttonConfig.selfTimer;
    if (buttonConfig.measurementParameters.enablePointCloud)
        std::cout << "\n\t- Scan Resolution: " << strPointCloudDensity(buttonConfig.measurementParameters.scanConfig.density);
    if (buttonConfig.measurementParameters.enableImages)
        std::cout << "\n\t- Imaging Configuration: " << strImagingMode(buttonConfig.measurementParameters.imagingConfig.imagingMode);
    std::cout << std::endl;
}

const char* strOptionStateId(Blk360G2_OptionStateId_t state)
{
    switch (state)
    {
    case Blk360G2_OptionStateId_Invalid:
        return "Invalid";
    case Blk360G2_OptionStateId_Enabled:
        return "Enabled";
    case Blk360G2_OptionStateId_Disabled:
        return "Disabled";
    default:
        return "Unknown";
    }
}

const char* strImagingMode(Blk360G2_ImagingMode_t imagingMode)
{
    switch (imagingMode)
    {
    case Blk360G2_ImagingMode_Invalid:
        return "Invalid";
    case Blk360G2_ImagingMode_LDR:
        return "LDR";
    case Blk360G2_ImagingMode_HDR:
        return "HDR";
    default:
        return "Unknown";
    }
}

const char* strPointCloudDensity(Blk360G2_PointCloudDensity_t density)
{
    switch (density)
    {
    case Blk360G2_PointCloudDensity_Invalid:
        return "Invalid";
    case Blk360G2_PointCloudDensity_High:
        return "High";
    case Blk360G2_PointCloudDensity_Medium:
        return "Medium";
    case Blk360G2_PointCloudDensity_Low:
        return "Low";
    case Blk360G2_PointCloudDensity_Ultralow:
        return "Ultralow";
    default:
        return "Unknown";
    }
}
}
