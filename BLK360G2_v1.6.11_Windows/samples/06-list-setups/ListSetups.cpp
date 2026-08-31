#include "PrintUtils.hpp"
#include <BLK360G2.h>

#include <cassert>
#include <cmath>
#include <iomanip>
#include <iostream>

namespace sample
{
void checkError();
void init();
void cleanup();
void listSetups();
void manipulateSetupMetadata(const Blk360G2_SetupHandle&, Blk360G2_SetupMetadata&);
}

namespace
{
Blk360G2_SessionHandle session{Blk360G2_Handle_Null()};
Blk360G2_DataManipulationWorkflowHandle dataManipulationWorkflow{Blk360G2_Handle_Null()};
Blk360G2_SetupEnumeratorHandle setupsEnumerator{Blk360G2_Handle_Null()};
}

int main()
{
    sample::init();

    sample::listSetups();

    sample::checkError();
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

    dataManipulationWorkflow = Blk360G2_DataManipulationWorkflow_Create(session);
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
    Blk360G2_SetupEnumerator_Release(setupsEnumerator);
    Blk360G2_DataManipulationWorkflow_Release(dataManipulationWorkflow);
    Blk360G2_Session_Release(session);
    Blk360G2_Api_Release();
}

void listSetups()
{
    bool firstSetupAltered = false;

    setupsEnumerator = Blk360G2_DataManipulationWorkflow_ListSetups(dataManipulationWorkflow);
    checkError();

    while (Blk360G2_SetupEnumerator_MoveNext(setupsEnumerator))
    {
        checkError();
        const auto setupHandle = Blk360G2_SetupEnumerator_GetCurrent(setupsEnumerator);
        checkError();
        auto metadata = Blk360G2_Setup_GetMetadata(setupHandle);
        checkError();

        if (!firstSetupAltered)
        {
            manipulateSetupMetadata(setupHandle, metadata);
            firstSetupAltered = true;
        }

        metadata = Blk360G2_Setup_GetMetadata(setupHandle);
        checkError();

        common::print(metadata);

        Blk360G2_Setup_Release(setupHandle);
        checkError();
    }
}

void manipulateSetupMetadata(const Blk360G2_SetupHandle& setupHandle, Blk360G2_SetupMetadata& metadata)
{
    for (std::size_t i = 0; i < std::size(metadata.pose.elements); i++)
    {
        metadata.pose.elements[i] = static_cast<double>(i);
    }

    Blk360G2_DataManipulationWorkflow_Setup_Update(dataManipulationWorkflow, setupHandle, metadata);
    checkError();
    Blk360G2_DataManipulationWorkflow_Setup_SetName(dataManipulationWorkflow, setupHandle, "Example setup name");
    checkError();
    Blk360G2_DataManipulationWorkflow_Setup_SetDescription(dataManipulationWorkflow, setupHandle, "Example setup description");
    checkError();
    Blk360G2_DataManipulationWorkflow_Setup_SetLocation(dataManipulationWorkflow, setupHandle, "Example setup location");
    checkError();
}
}
