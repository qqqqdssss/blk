# BLK360G2 Sample
## Enable Logger
### Overview

This sample introduces user to enabling and setting up logger.
Configurable options:
* Logger enabled/disabled.
* Truncate file.
* Path to log file.


### Building

Configure and build in root samples folder only.

```
cmake -S . -B build -G "{generator}" -DCMAKE_PREFIX_PATH="{BLK360G2_lib_install_dir}" -DCMAKE_BUILD_TYPE="{Debug/Release}"

cmake --build build --config {Debug/Release} --target BLK360G2Sample-EnableLogger
```
