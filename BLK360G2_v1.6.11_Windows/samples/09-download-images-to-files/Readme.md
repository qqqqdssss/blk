# BLK360G2 Sample
## Download images to files
### Overview

This sample introduces user to listing images per each setup,
downloading all of them and acquiring access to unprocessed data.

### Building

Configure and build in root samples folder only.

```
cmake -S . -B build -G "{generator}" -DCMAKE_PREFIX_PATH="{BLK360G2_lib_install_dir}" -DCMAKE_BUILD_TYPE="{Debug/Release}"

cmake --build build --config {Debug/Release} --target BLK360G2Sample-DownloadImagesToFiles
```
