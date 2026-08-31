# BLK360G2 Sample
## Stitch Office panorama
### Overview

This sample introduces user to stitching panorama using images from office pipeline.
It downloads raw images from selected setup, processes them using the office pipeline,
and finally stitches them together. The resulting stitched panorama is saved to EXR file.

### Building

Configure and build in root samples folder only.

```
cmake -S . -B build -G "{generator}" -DCMAKE_PREFIX_PATH="{BLK360G2_lib_install_dir}" -DCMAKE_BUILD_TYPE="{Debug/Release}"

cmake --build build --config {Debug/Release} --target BLK360G2Sample-StitchOfficePanorama
```
