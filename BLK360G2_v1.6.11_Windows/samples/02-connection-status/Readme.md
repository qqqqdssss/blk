# BLK360G2 Sample
## Connection Status Events
### Overview

Basic usage of the BLK360G2 library.
1. Connecting to the device.
2. Fetching connection status.
3. Subscribing to connection status changed events.
4. Consuming events until there are no events for timeout time.
5. Releasing resources.

### Building

Configure and build in root samples folder only.

```
cmake -S . -B build -G "{generator}" -DCMAKE_PREFIX_PATH="{BLK360G2_lib_install_dir}" -DCMAKE_BUILD_TYPE="{Debug/Release}"

cmake --build build --config {Debug/Release} --target BLK360G2Sample-ConnectionStatus
```
