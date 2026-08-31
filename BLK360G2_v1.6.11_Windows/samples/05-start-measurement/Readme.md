# BLK360G2 Sample
## Start measurement
### Overview

This sample introduces user to initiating a measurement
and its possible parameters.

As a result of measurement, a setup is created on the device
which represents associated data.

### Building

Configure and build in root samples folder only.

```
cmake -S . -B build -G "{generator}" -DCMAKE_PREFIX_PATH="{BLK360G2_lib_install_dir}" -DCMAKE_BUILD_TYPE="{Debug/Release}"

cmake --build build --config {Debug/Release} --target BLK360G2Sample-StartMeasurement
```
