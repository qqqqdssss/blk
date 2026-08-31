# BLK360G2 Sample
## Tags
### Overview

This sample introduces user to image capture events,
as well as downloading images during the scan.

### Building

Configure and build in root samples folder only.

```
cmake -S . -B build -G "{generator}" -DCMAKE_PREFIX_PATH="{BLK360G2_lib_install_dir}" -DCMAKE_BUILD_TYPE="{Debug/Release}"

cmake --build build --config {Debug/Release} --target BLK360G2Sample-MeasurementImageCaptureEvents
```
