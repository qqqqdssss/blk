# Metadata Structures

```mermaid
classDiagram
    direction LR
    Thumbnail "0..1" --o "1" Setup
    Tag "0..*" --o "1" Setup
    Setup "1" o-- "0..*" SetupLink
    Job "1" o-- "*" Setup
    Tag "*" --o "1" Job
    Job "1" o-- "*" Bundle
    Thumbnail "0..1" --o "1" Job
    Bundle "1" o-- "*" Setup
    Thumbnail "0..1" --o "1" Tag

    Job : Blk360G2_UUID uuid
    Job : Blk360G2_nanoseconds_t created
    Job : Blk360G2_nanoseconds_t updated
    Job : uint32_t version
    Job : bool hasThumbnail
    Job : const char* name
    Job : const char* setupNameTemplate
    Job : const char* description
    Job : const char* location

    Bundle : Blk360G2_UUID uuid
    Bundle : uint32_t version
    Bundle : const char* name

    Tag : Blk360G2_UUID uuid
    Tag : Blk360G2_Point position
    Tag : Blk360G2_BlobHeader blobHeader
    Tag : uint32_t version
    Tag : bool hasPosition
    Tag : bool hasThumbnail
    Tag : bool hasBlob
    Tag : const char* name

    Thumbnail : Blk360G2_UUID uuid
    Thumbnail : Blk360G2_MimeType type
    Thumbnail : uint32_t version
    Thumbnail : const char data
    Thumbnail : uint64_t size

    SetupLink : Blk360G2_UUID sourceSetupUuid
    SetupLink : Blk360G2_UUID targetSetupUuid
    SetupLink : Blk360G2_LinkType_t type

    Setup : Blk360G2_UUID uuid
    Setup : bool hasThumbnail
    Setup : Blk360G2_nanoseconds_t created
    Setup : Blk360G2_nanoseconds_t updated
    Setup : bool readOnly
    Setup : uint64_t size
    Setup : Blk360G2_PointCloudDensity_t scanResolution
    Setup : Blk360G2_PlanarResolution scanRaster
    Setup : bool hasVisResult
    Setup : Blk360G2_VisResult visResult
    Setup : Blk360G2_ImagingMode_t imagingMode
    Setup : Blk360G2_CaptureState_t captureState
    Setup : Blk360G2_Matrix4 pose
    Setup : bool hasPose
    Setup : Blk360G2_Matrix4 tiltMatrix
    Setup : uint32_t version
    Setup : const char* name
    Setup : const char* description
    Setup : const char* location
```

## Job

Job is a collection of setups. It contains its uuid, information about when it was created and most recently updated, its version, name, description, location and setup name template. It can also store a thumbnail, a collection of bundles and tags. Newly created setups are automatically added to a currently active job.

## Bundle

Bundle allows to group a selection of setups. It also contains its uuid, version and name.

## Thumbnail

Thumbnail is a miniature setup representation. It contains its uuid, version, data as a binary blob, its size and MIME type. Aside from setups themselves, thumbnails can be also present in jobs and tags.

## Setup Link

Setup link is a metadata structure that allows to bind source and target setups together, as well as to mark them as positioned in regard to each other. Positioning can be established manually or automatically. To add a setup link between two setups it is necessary for both of them to be contained in the same bundle.

## Tag

Tag is an arbitrary data file (jpeg, pdf, etc) which can be associated with a job or a setup. Tag structure has its uuid, version, name, description, position and thumbnail. Tag's data blob is described by blob header.

## Metadata synchronization

It is important to be aware that updating a child structure bumps the version of its parent structures. E.g. adding setup link not only bumps versions of setups that are being linked, but also version of the bundle, containing said setups. If the bundle is present in a job, job's version will be incremented as well. Because of that, it is necessary to synchronize metadata with the device after performing any kind of operation that updates metadata structures contained in other structures. To do that please use proper `RefreshMetadata` or `GetRefreshedMetadata` function.

## Usage Examples

### Creating job

```cpp
const auto jobMetadata = Blk360G2_JobMetadata_New(jobUuid);
checkError();

const auto jobHandle = Blk360G2_DataManipulationWorkflow_Job_Create(dataManipulationWorkflow, jobMetadata, jobName);
checkError();
```

### Listing jobs

```cpp
auto jobsEnumerator = Blk360G2_DataManipulationWorkflow_ListJobs(dataManipulationWorkflow);
checkError();

while (Blk360G2_JobEnumerator_MoveNext(jobsEnumerator))
{
    checkError();

    const auto jobHandle = Blk360G2_JobEnumerator_GetCurrent(jobsEnumerator);
    checkError();

    const auto jobMetadata = Blk360G2_Job_GetMetadata(jobHandle);
    checkError();
    common::print(jobMetadata);

    Blk360G2_Job_Release(jobHandle);
    checkError();
}
Blk360G2_JobEnumerator_Release(jobsEnumerator);
checkError();
```

### Setting and getting job metadata

```cpp
Blk360G2_DataManipulationWorkflow_Job_SetName(dataManipulationWorkflow, jobHandle, jobName);
checkError();
const auto name = Blk360G2_Job_GetName(jobHandle);
checkError();

Blk360G2_DataManipulationWorkflow_Job_SetNameTemplate(dataManipulationWorkflow, jobHandle, nameTemplate);
checkError();
const auto nameTemplate = Blk360G2_Job_GetNameTemplate(jobHandle);
checkError();

Blk360G2_DataManipulationWorkflow_Job_SetDescription(dataManipulationWorkflow, jobHandle, description);
checkError();
const auto description = Blk360G2_Job_GetDescription(jobHandle);
checkError();

Blk360G2_DataManipulationWorkflow_Job_SetLocation(dataManipulationWorkflow, jobHandle, location);
checkError();
const auto location = Blk360G2_Job_GetLocation(jobHandle);
checkError();
```

### Setting and getting active job

```cpp
Blk360G2_DataManipulationWorkflow_SetActiveJob(dataManipulationWorkflow, jobUuid);
checkError();
const auto activeJobUuid = Blk360G2_DataManipulationWorkflow_GetActiveJob(dataManipulationWorkflow);
checkError();
```

### Creating thumbnail from jpg file

```cpp
std::ifstream thumbnailFile(fileName.data(), std::ios::binary);

if (!thumbnailFile.is_open())
{
    std::cout << "Cannot open thumbnail file\n";
    cleanup();
    exit(EXIT_FAILURE);
}

std::vector<char> buffer(std::istreambuf_iterator<char>(thumbnailFile), {});

const auto thumbnailHandle = Blk360G2_DataManipulationWorkflow_Thumbnail_Create(dataManipulationWorkflow, buffer.size(), buffer.data(), Blk360G2_MimeType{"image/jpg"});
checkError();
```

### Adding thumbnail to setup

```cpp
const auto setupHandle = Blk360G2_DataManipulationWorkflow_GetSetupByUuid(dataManipulationWorkflow, setupUuid);
checkError();

auto setupMetadata = Blk360G2_Setup_GetMetadata(setupHandle);
checkError();

setupMetadata.hasThumbnail = true;
setupMetadata.thumbnailUuid = thumbnailUuid;

Blk360G2_DataManipulationWorkflow_Setup_Update(dataManipulationWorkflow, setupHandle, setupMetadata);
checkError();
```

### Removing thumbnail from setup

```cpp
const auto setupHandle = Blk360G2_DataManipulationWorkflow_GetSetupByUuid(dataManipulationWorkflow, setupUuid);
checkError();

auto setupMetadata = Blk360G2_Setup_GetMetadata(setupHandle);
checkError();

setupMetadata.hasThumbnail = false;

Blk360G2_DataManipulationWorkflow_Setup_Update(dataManipulationWorkflow, setupHandle, setupMetadata);
checkError();
```

### Saving thumbnail to file

```cpp
const auto thumbnailHandle = Blk360G2_DataManipulationWorkflow_GetThumbnailByUuid(dataManipulationWorkflow, thumbnailUuid);
checkError();

const char* data = Blk360G2_Thumbnail_GetData(thumbnailHandle);
checkError();

uint64_t dataSize = Blk360G2_Thumbnail_GetDataSizeInBytes(thumbnailHandle);
checkError();

std::ofstream thumbnailFile(fileName.data(), std::ios::binary);
thumbnailFile.write(data, dataSize);
```

### Adding setup link

```cpp
auto bundle = Blk360G2_DataManipulationWorkflow_Bundle_Create(dataManipulationWorkflow, bundleName);
checkError();

Blk360G2_DataManipulationWorkflow_Bundle_AddSetup(dataManipulationWorkflow, bundleHandle, mainSetupUuid);
checkError();

Blk360G2_DataManipulationWorkflow_Bundle_AddSetup(dataManipulationWorkflow, bundleHandle, linkedSetupUuid);
checkError();

auto mainSetup = Blk360G2_DataManipulationWorkflow_GetSetupByUuid(dataManipulationWorkflow, mainSetupUuid);
checkError();

auto setupLink = Blk360G2_SetupLink{linkedSetupUuid, Blk360G2_LinkType_Manual};
Blk360G2_DataManipulationWorkflow_AddSetupLink(dataManipulationWorkflow, mainSetup, setupLink);
checkError();

Blk360G2_DataManipulationWorkflow_Bundle_RefreshMetadata(dataManipulationWorkflow, bundleHandle);
checkError();
```

### Creating tag

```cpp
auto tagMetadata = Blk360G2_TagMetadata_New();
tagMetadata.uuid = tagUuid;
checkError();

const auto tagHandle = Blk360G2_DataManipulationWorkflow_Tag_Create(
    dataManipulationWorkflow,
    tagMetadata,
    tagName,
    tagDescription);
checkError();
```

### Uploading tag data using stream API

```cpp
const auto stream = Blk360G2_DataManipulationWorkflow_Tag_UploadBlobDataStream(dataManipulationWorkflow, tagHandle, data.size(), &mimeType);
checkError();

const char* cstr = data.c_str();
for (std::size_t i = 0; i < data.size(); ++i)
{
    Blk360G2_Stream_Write(stream, cstr + i, 1);
    checkError();
}

Blk360G2_Stream_Release(stream);
checkError();
```

### Uploading tag data

```cpp
const auto onUploadProgressSubscription = Blk360G2_DataManipulationWorkflow_OnBlobUploadProgress(dataManipulationWorkflow, eventQueue);
checkError();

const auto onErrorSubscription = Blk360G2_DataManipulationWorkflow_OnError(dataManipulationWorkflow, eventQueue);
checkError();

const auto dataSize = data.size() + 1; // Need to include trailing '0'

Blk360G2_DataManipulationWorkflow_Tag_UploadBlobData(dataManipulationWorkflow, tagHandle, dataSize, data.c_str(), &mimeType);
checkError();

while (Blk360G2_EventQueue_Wait(eventQueue, 5000))
{
    checkError();

    if (Blk360G2_EventQueue_IsEmpty(eventQueue))
    {
        checkError();
        std::cout << "Event queue timeout.\n";
        break;
    }

    const auto event = Blk360G2_EventQueue_Pop(eventQueue);
    checkError();

    if (event.sender.handle == onUploadProgressSubscription.handle)
    {
        std::cout << "Upload progress " << static_cast<float>(event.blobUploadProgress.uploadedSize) / static_cast<double>(event.blobUploadProgress.totalSize) << "\n";
        if (event.blobUploadProgress.uploadedSize == event.blobUploadProgress.totalSize)
        {
            std::cout << "Blob upload and tag update done." << std::endl;
            break;
        }
    }
    else if (event.sender.handle == onErrorSubscription.handle)
    {
        std::cout << "Error uploading blob: " << event.error.message << '\n';
        cleanup();
        exit(EXIT_FAILURE);
    }
}
```

### Downloading tag data using stream API

```cpp
const auto stream = Blk360G2_DataManipulationWorkflow_Tag_DownloadBlobDataStream(dataManipulationWorkflow, tagHandle);
checkError();

std::string buffer((Blk360G2_Stream_Size(stream)), '\0');
checkError();

for (unsigned i = 0; i < buffer.size(); ++i)
{
    const auto read = Blk360G2_Stream_Read(stream, buffer.data() + i, 1);
    checkError();

    if (read != 1)
    {
        std::cerr << "Read different number of bytes than expected: " << read << std::endl;

        cleanup();
        exit(EXIT_FAILURE);
    }
}

Blk360G2_Stream_Release(stream);
checkError();
```

### Downloading tag data

```cpp
const auto onDownloadProgressSubscription = Blk360G2_DataManipulationWorkflow_OnBlobDownloadProgress(dataManipulationWorkflow, eventQueue);
checkError();

const auto onErrorSubscription = Blk360G2_DataManipulationWorkflow_OnError(dataManipulationWorkflow, eventQueue);
checkError();

Blk360G2_DataManipulationWorkflow_Tag_DownloadBlobData(dataManipulationWorkflow, tagHandle);
checkError();

while (Blk360G2_EventQueue_Wait(eventQueue, 5000))
{
    checkError();

    if (Blk360G2_EventQueue_IsEmpty(eventQueue))
    {
        checkError();
        std::cout << "Event queue timeout.\n";
        break;
    }

    const auto event = Blk360G2_EventQueue_Pop(eventQueue);
    checkError();

    if (event.sender.handle == onDownloadProgressSubscription.handle)
    {
        if (event.blobDownloadProgress.downloadedSize == event.blobDownloadProgress.totalSize)
        {
            std::cout << "Blob download done." << std::endl;
            break;
        }
    }
    else if (event.sender.handle == onErrorSubscription.handle)
    {
        std::cout << "Error downloading blob: " << event.error.message << '\n';
        cleanup();
        exit(EXIT_FAILURE);
    }
}
```
