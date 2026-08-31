# BLK360G2 Sample
## Get service report
### Overview

This sample introduces user to generating and downloading
service report from the device using streams.

### Building

Configure and build in root samples folder only.

```
cmake -S . -B build -G "{generator}" -DCMAKE_PREFIX_PATH="{BLK360G2_lib_install_dir}" -DCMAKE_BUILD_TYPE="{Debug/Release}"

cmake --build build --config {Debug/Release} --target BLK360G2Sample-GetServiceReport
```
