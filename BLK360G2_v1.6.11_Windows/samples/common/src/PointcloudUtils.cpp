#include "PointcloudUtils.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>

namespace common
{
struct CartesianPoint
{
    float x, y, z, intensity;
};

struct PolarPoint
{
    float hAngle, vAngle, distance, intensity;

    CartesianPoint toCartesian() const
    {
        CartesianPoint cartesian;

        cartesian.x = -distance * std::sin(vAngle) * std::sin(hAngle);
        cartesian.y = -distance * std::cos(vAngle);
        cartesian.z = -distance * std::sin(vAngle) * std::cos(hAngle);
        cartesian.intensity = intensity;

        return cartesian;
    }

    bool isInvalid() const
    {
        return std::abs(hAngle) <= std::numeric_limits<float>::epsilon()
               && std::abs(vAngle) <= std::numeric_limits<float>::epsilon()
               && std::abs(distance) <= std::numeric_limits<float>::epsilon()
               && std::abs(intensity) <= std::numeric_limits<float>::epsilon();
    }
};

struct Color
{
    float r, g, b;
};

void writeChunk(std::ofstream& outFile, const char* chunkData, std::uint64_t chunkSize)
{
    const std::size_t totalElements = chunkSize / sizeof(PolarPoint);

    const auto* dataStart = reinterpret_cast<const PolarPoint*>(chunkData);
    const auto* dataEnd = dataStart + totalElements;

    for (const auto* polarPoint = dataStart; polarPoint != dataEnd; polarPoint++)
    {
        if (polarPoint->isInvalid())
        {
            continue; // omit this point
        }

        const auto cartesianPoint = polarPoint->toCartesian();
        outFile << cartesianPoint.x << ';' << cartesianPoint.y << ';' << cartesianPoint.z << ';' << cartesianPoint.intensity << '\n';
    }
}

int convertColorComponent(float value)
{
    return std::clamp(static_cast<int>(value * 255), 0, 255);
}

void writeChunk(std::ofstream& outFile, const char* chunkData, std::uint64_t chunkSize, const char* colorData, std::uint64_t colorSize)
{
    const std::size_t totalElements = chunkSize / sizeof(PolarPoint);
    const std::size_t totalColors = colorSize / sizeof(Color);

    assert(totalElements == totalColors);

    const auto* dataStart = reinterpret_cast<const PolarPoint*>(chunkData);
    const auto* dataEnd = dataStart + totalElements;

    const auto* colorsStart = reinterpret_cast<const Color*>(colorData);
    const auto* colorsEnd = colorsStart + totalColors;

    const auto* polarPoint = dataStart;
    const auto* pointColor = colorsStart;

    for (; polarPoint != dataEnd && pointColor != colorsEnd; polarPoint++, pointColor++)
    {
        if (polarPoint->isInvalid())
        {
            continue; // omit this point
        }

        const auto cartesianPoint = polarPoint->toCartesian();
        outFile << cartesianPoint.x << ';' << cartesianPoint.y << ';' << cartesianPoint.z << ';'
                << convertColorComponent(pointColor->r) << ";" << convertColorComponent(pointColor->g) << ";" << convertColorComponent(pointColor->b) << "\n";
    }
}
}
