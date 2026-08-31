#include "UuidUtils.hpp"
#include <BLK360G2.h>

#include <iostream>

namespace sample
{
void init();
void checkError();
void cleanup();
Blk360G2_JobHandle createJob(int = 3);

Blk360G2_UUID jobUuid{};
}

namespace
{
Blk360G2_SessionHandle session{Blk360G2_Handle_Null()};
Blk360G2_DataManipulationWorkflowHandle dataManipulationWorkflow{Blk360G2_Handle_Null()};
Blk360G2_Transaction transaction;

std::string originalJobName;
std::string jobNameToDrop;
std::string finalJobName;
}

int main()
{
    sample::init();

    transaction = Blk360G2_DataManipulationWorkflow_Transaction_Open(dataManipulationWorkflow);
    sample::checkError();

    {
        const auto jobHandle = sample::createJob();

        Blk360G2_Job_Release(jobHandle);
        sample::checkError();
    }

    Blk360G2_DataManipulationWorkflow_Transaction_Commit(dataManipulationWorkflow, transaction);
    sample::checkError();

    {
        const auto jobHandle = Blk360G2_DataManipulationWorkflow_GetJobByUuid(dataManipulationWorkflow, sample::jobUuid);
        sample::checkError();

        originalJobName = Blk360G2_Job_GetName(jobHandle);
        sample::checkError();

        std::cout << "Job name after creation, transaction committed: " << originalJobName << '\n';

        Blk360G2_Job_Release(jobHandle);
        sample::checkError();
    }

    transaction = Blk360G2_DataManipulationWorkflow_Transaction_Open(dataManipulationWorkflow);
    sample::checkError();

    {
        const auto jobHandle = Blk360G2_DataManipulationWorkflow_GetJobByUuid(dataManipulationWorkflow, sample::jobUuid);
        sample::checkError();

        Blk360G2_DataManipulationWorkflow_Job_SetName(dataManipulationWorkflow, jobHandle, "newJobNameToBeDropped");
        sample::checkError();

        jobNameToDrop = Blk360G2_Job_GetName(jobHandle);
        sample::checkError();

        std::cout << "Opened new transaction, job name changed to: " << jobNameToDrop << '\n';

        Blk360G2_Job_Release(jobHandle);
        sample::checkError();
    }

    Blk360G2_DataManipulationWorkflow_Transaction_Rollback(dataManipulationWorkflow);
    sample::checkError();

    {
        const auto jobHandle = Blk360G2_DataManipulationWorkflow_GetJobByUuid(dataManipulationWorkflow, sample::jobUuid);
        sample::checkError();

        finalJobName = Blk360G2_Job_GetName(jobHandle);
        sample::checkError();

        std::cout << "Rolled back transaction, job name is: " << finalJobName << '\n';

        Blk360G2_Job_Release(jobHandle);
        sample::checkError();
    }

    transaction = Blk360G2_DataManipulationWorkflow_Transaction_Open(dataManipulationWorkflow);
    sample::checkError();

    {
        const auto jobHandle = Blk360G2_DataManipulationWorkflow_GetJobByUuid(dataManipulationWorkflow, sample::jobUuid);
        sample::checkError();

        Blk360G2_DataManipulationWorkflow_Job_Delete(dataManipulationWorkflow, jobHandle);
        sample::checkError();

        Blk360G2_Job_Release(jobHandle);
        sample::checkError();
    }

    Blk360G2_DataManipulationWorkflow_Transaction_Commit(dataManipulationWorkflow, transaction);
    sample::checkError();

    sample::cleanup();
    return finalJobName == originalJobName ? EXIT_SUCCESS : EXIT_FAILURE;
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
    Blk360G2_DataManipulationWorkflow_Release(dataManipulationWorkflow);
    Blk360G2_Session_Release(session);
    Blk360G2_Api_Release();
}

Blk360G2_JobHandle createJob(int retryCount)
{
    std::cout << "Creating job\n";
    const auto uuid = common::generateUuid();
    const auto jobMetadata = Blk360G2_JobMetadata_New(uuid);
    checkError();

    const auto jobHandle = Blk360G2_DataManipulationWorkflow_Job_Create(dataManipulationWorkflow, jobMetadata, "originalJobName");

    // retry if failed and retryCount is not 0
    const Blk360G2_Error error = Blk360G2_Api_GetLastError();
    if (error.code == Blk360G2_Error_Ok)
    {
        jobUuid = jobMetadata.uuid;
        return jobHandle;
    }
    else if (retryCount > 0)
    {
        std::cout << "Failed to create job, trying again.\n";
        return createJob(--retryCount);
    }
    std::cerr << error.message << std::endl;
    cleanup();
    exit(EXIT_FAILURE);
}
}
