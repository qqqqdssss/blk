# BLK360G2 Sample
## Vis Trajectory
### Overview

This sample introduces user to Vis Trajectory scenario as described below:

1. Starts Vis Stream.
2. Starts measurement, waits until finished and displays setup metadata.
3. Asks user to move the scanner and awaits for input in order to start second scan (if the first one was finished successfully).
4. Performs second measurement and displays setup metadata.

During this scenario, all events related to both measurement and Vis stream are being displayed on the console.

### Building

Configure and build in root samples folder only.

```
cmake -S . -B build -G "{generator}" -DCMAKE_PREFIX_PATH="{BLK360G2_lib_install_dir}" -DCMAKE_BUILD_TYPE="{Debug/Release}"

cmake --build build --config {Debug/Release} --target BLK360G2Sample-VisTrajectory
```
