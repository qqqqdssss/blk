# BLK360G2 Sample
## Bundles
### Overview

This sample introduces user to force deleting setup,
which means setup can be deleted even if it
in bundle

### Building

Configure and build in root samples folder only.

```
cmake -S . -B build -G "{generator}" -DCMAKE_PREFIX_PATH="{BLK360G2_lib_install_dir}" -DCMAKE_BUILD_TYPE="{Debug/Release}"

cmake --build build --config {Debug/Release} --target BLK360G2Sample-DeleteSetupForce
```
