# BLK360G2 Sample
## List setups
### Overview

A setup is the result of starting a measurement.

This sample introduces user to listing setups
stored on device and their properties.

### Building

Configure and build in root samples folder only.

```
cmake -S . -B build -G "{generator}" -DCMAKE_PREFIX_PATH="{BLK360G2_lib_install_dir}" -DCMAKE_BUILD_TYPE="{Debug/Release}"

cmake --build build --config {Debug/Release} --target BLK360G2Sample-ListSetups
```
