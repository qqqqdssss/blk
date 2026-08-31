# BLK360G2 Sample
## User config
### Overview

Button config is a set of parameters defining device action
upon pressing the physical on-device button.

This sample introduces user to getting/setting/resetting
button config on device and to getting/setting switchable options.

### Building

Configure and build in root samples folder only.

```
cmake -S . -B build -G "{generator}" -DCMAKE_PREFIX_PATH="{BLK360G2_lib_install_dir}" -DCMAKE_BUILD_TYPE="{Debug/Release}"

cmake --build build --config {Debug/Release} --target BLK360G2Sample-UserConfig
```
