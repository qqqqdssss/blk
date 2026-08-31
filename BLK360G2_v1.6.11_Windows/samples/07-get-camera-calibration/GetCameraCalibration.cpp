#include "PrintUtils.hpp"
#include <BLK360G2.h>

#include <iomanip>
#include <iostream>

namespace sample
{
void init();
void checkError();
void cleanup();
void printIntrinsic(const Blk360G2_CameraCalibration&);
}

namespace
{
Blk360G2_SessionHandle session{Blk360G2_Handle_Null()};
Blk360G2_DataManipulationWorkflowHandle dataManipulationWorkflow{Blk360G2_Handle_Null()};
Blk360G2_CalibrationIntrinsic_ContainerEnumeratorHandle intrinsicEnumerator{Blk360G2_Handle_Null()};
Blk360G2_CameraModel_ContainerEnumeratorHandle cameraModelEnumerator{Blk360G2_Handle_Null()};
}

int main()
{
    sample::init();

    const auto cameraPosition = Blk360G2_CameraPosition_LeftBottom;
    const auto calibration = Blk360G2_DataManipulationWorkflow_GetCameraCalibration(dataManipulationWorkflow, cameraPosition);
    sample::checkError();

    common::print(cameraPosition);
    common::print(calibration);
    sample::printIntrinsic(calibration);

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
}

void cleanup()
{
    if (cameraModelEnumerator.handle != Blk360G2_Handle_Null())
    {
        Blk360G2_ContainerEnumerator_Release(cameraModelEnumerator);
    }

    Blk360G2_ContainerEnumerator_Release(intrinsicEnumerator);
    Blk360G2_DataManipulationWorkflow_Release(dataManipulationWorkflow);
    Blk360G2_Session_Release(session);
    Blk360G2_Api_Release();
}

void printIntrinsic(const Blk360G2_CameraCalibration& calibration)
{
    intrinsicEnumerator = calibration.intrinsicHandle;

    std::cout << "Intrinsic:\n";

    while (Blk360G2_ContainerEnumerator_MoveNext(intrinsicEnumerator))
    {
        checkError();

        const auto intrinsic = Blk360G2_ContainerEnumerator_GetCurrent_CalibrationIntrinsic(intrinsicEnumerator);
        checkError();

        cameraModelEnumerator = intrinsic.modelsHandle;

        common::print(static_cast<Blk360G2_ImagePlane>(intrinsic.imagePlane));

        while (Blk360G2_ContainerEnumerator_MoveNext(cameraModelEnumerator))
        {
            checkError();
            auto cameraModel = Blk360G2_ContainerEnumerator_GetCurrent_CameraModel(cameraModelEnumerator);
            checkError();

            common::print(cameraModel);
        }

        Blk360G2_ContainerEnumerator_Release(cameraModelEnumerator);
        cameraModelEnumerator = {Blk360G2_Handle_Null()};
        checkError();
    }
}
}
