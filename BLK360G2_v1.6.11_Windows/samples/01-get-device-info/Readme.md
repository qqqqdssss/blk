# BLK360G2 Sample
## Get device info
### Overview

Basic usage of the BLK360G2 library.
1. Connecting to the device.
2. Fetching device's information.
3. Fetching device's battery level.
4. Fetching device's storage usage.
5. Releasing resources

### Building

Configure and build in root samples folder only.

```
cmake -S . -B build -G "{generator}" -DCMAKE_PREFIX_PATH="{BLK360G2_lib_install_dir}" -DCMAKE_BUILD_TYPE="{Debug/Release}"

cmake --build build --config {Debug/Release} --target BLK360G2Sample-GetDeviceInfo
```
