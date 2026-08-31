#pragma once

#include <fstream>

namespace common
{
void writeChunk(std::ofstream&, const char*, std::uint64_t);
void writeChunk(std::ofstream& outFile, const char* chunkData, std::uint64_t chunkSize, const char* colorData, std::uint64_t colorSize);
}
