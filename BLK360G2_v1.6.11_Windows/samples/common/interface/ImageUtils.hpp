#pragma once

#include "BLK360G2.h"

#include <string>

namespace common
{
void saveImageToFile(uint64_t, const char*, const Blk360G2_ImageMetadata&);
void saveImageToFile(uint64_t, const char*, const Blk360G2_ImageMetadata&, const Blk360G2_ImageMetadata&);
void saveImageToFile(uint64_t, const char*, const Blk360G2_ImageMetadata&, const std::string& baseName);
void saveImageToFile(uint64_t, const char*, const Blk360G2_ImageMetadata&, const char* suffix);
void saveHdrBracketToFile(uint64_t, const char*, const Blk360G2_ImageMetadata&, unsigned, unsigned);
void writeCalibration(const Blk360G2_ImageCalibration&, const Blk360G2_ImageMetadata&);
}
