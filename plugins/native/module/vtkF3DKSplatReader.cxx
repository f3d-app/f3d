#include "vtkF3DKSplatReader.h"

#include <vtkFileResourceStream.h>
#include <vtkFloatArray.h>
#include <vtkInformationVector.h>
#include <vtkNew.h>
#include <vtkObjectFactory.h>
#include <vtkPointData.h>
#include <vtkPoints.h>
#include <vtkPolyData.h>
#include <vtkResourceStream.h>
#include <vtkSmartPointer.h>
#include <vtkUnsignedCharArray.h>

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <utility>
#include <vector>

namespace
{
/**
 * Sizes in bytes of the main header, of a section header and of a bucket center.
 */
constexpr std::size_t MainHeaderSize = 4096;
constexpr std::size_t SectionHeaderSize = 1024;
constexpr std::size_t BucketCenterSize = 3 * sizeof(float);

/**
 * Bounds of the spherical harmonics values of a file that does not store them.
 */
constexpr float DefaultMinHarmonic = -1.5f;
constexpr float DefaultMaxHarmonic = 1.5f;

/**
 * Range of the quantized positions of a section that does not store it.
 */
constexpr uint32_t DefaultPositionRange = 32767;

/**
 * Highest spherical harmonics degree of the format, and names of the output arrays of
 * the coefficients of degrees 1 and 2.
 */
constexpr int MaxHarmonicsDegree = 2;
constexpr const char* HarmonicsNames[8] = { "sh1m1", "sh10", "sh1p1", "sh2m2", "sh2m1", "sh20",
  "sh2p1", "sh2p2" };

/**
 * Fields of a section header that are needed to read the section, and the size in bytes
 * of its data.
 */
struct Section
{
  uint32_t MaxSplatCount = 0;
  uint32_t BucketSize = 0;
  uint32_t BucketCount = 0;
  float BucketBlockSize = 0.f;
  uint16_t BucketStorageSize = 0;
  uint32_t PositionRange = 0;
  uint32_t FullBucketCount = 0;
  uint32_t PartialBucketCount = 0;
  uint16_t HarmonicsDegree = 0;
  uint64_t DataSize = 0;
};

/**
 * Fields of the main header that are needed to read the file, and its sections.
 */
struct Layout
{
  uint16_t CompressionLevel = 0;
  float MinHarmonic = 0.f;
  float MaxHarmonic = 0.f;
  std::vector<Section> Sections;
};

/**
 * Output arrays, one tuple per splat. Harmonics holds one array per coefficient.
 */
struct Splats
{
  vtkNew<vtkFloatArray> Position;
  vtkNew<vtkFloatArray> Scale;
  vtkNew<vtkFloatArray> Rotation;
  vtkNew<vtkUnsignedCharArray> Color;
  std::vector<vtkSmartPointer<vtkUnsignedCharArray>> Harmonics;
};

//----------------------------------------------------------------------------
/**
 * Return the value of type T stored at the given byte offset of a buffer.
 */
template<typename T>
T ValueAt(const unsigned char* buffer, std::size_t offset)
{
  T value;
  std::memcpy(&value, buffer + offset, sizeof(T));
  return value;
}

//----------------------------------------------------------------------------
/**
 * Return the value of a 16-bit float.
 * Based on decode_half in IETF RFC 8949, Appendix D.
 */
float HalfToFloat(uint16_t half)
{
  const int exponent = (half >> 10) & 0x1f;
  const int mantissa = half & 0x3ff;
  float value;
  if (exponent == 0)
  {
    value = std::ldexp(static_cast<float>(mantissa), -24);
  }
  else if (exponent != 31)
  {
    value = std::ldexp(static_cast<float>(mantissa + 1024), exponent - 25);
  }
  else
  {
    value = mantissa == 0 ? std::numeric_limits<float>::infinity()
                          : std::numeric_limits<float>::quiet_NaN();
  }
  return (half & 0x8000) ? -value : value;
}

//----------------------------------------------------------------------------
/**
 * Return the number of spherical harmonics values of a splat for the given degree:
 * three color channels for each coefficient above degree 0.
 */
std::size_t HarmonicsCount(int degree)
{
  return 3 * ((degree + 1) * (degree + 1) - 1);
}

//----------------------------------------------------------------------------
/**
 * Return the size in bytes of a splat: 10 values for position, scale and rotation,
 * 4 color bytes, then the spherical harmonics values.
 */
std::size_t SplatSize(int level, int degree)
{
  const std::size_t valueSize = level == 0 ? sizeof(float) : sizeof(uint16_t);
  const std::size_t harmonicSize = level == 2 ? sizeof(uint8_t) : valueSize;
  return 10 * valueSize + 4 * sizeof(uint8_t) + ::HarmonicsCount(degree) * harmonicSize;
}

//----------------------------------------------------------------------------
/**
 * Read the headers of the stream into layout and leave the stream at the start of the
 * data of the first section. Return false if this is not a supported KSplat file.
 */
bool ReadLayout(vtkResourceStream* stream, Layout& layout)
{
  stream->Seek(0, vtkResourceStream::SeekDirection::End);
  const uint64_t streamSize = static_cast<uint64_t>(stream->Tell());
  stream->Seek(0, vtkResourceStream::SeekDirection::Begin);

  std::vector<unsigned char> mainHeader(::MainHeaderSize);
  if (stream->Read(mainHeader.data(), mainHeader.size()) != mainHeader.size())
  {
    return false;
  }

  const uint8_t versionMajor = ::ValueAt<uint8_t>(mainHeader.data(), 0);
  const uint8_t versionMinor = ::ValueAt<uint8_t>(mainHeader.data(), 1);
  const uint32_t maxSectionCount = ::ValueAt<uint32_t>(mainHeader.data(), 4);
  const uint32_t maxSplatCount = ::ValueAt<uint32_t>(mainHeader.data(), 12);
  const uint16_t compressionLevel = ::ValueAt<uint16_t>(mainHeader.data(), 20);
  const float minHarmonic = ::ValueAt<float>(mainHeader.data(), 36);
  const float maxHarmonic = ::ValueAt<float>(mainHeader.data(), 40);

  if (versionMajor != 0 || versionMinor != 1 || compressionLevel > 2 || maxSectionCount == 0)
  {
    return false;
  }

  const uint64_t headersSize =
    ::MainHeaderSize + static_cast<uint64_t>(maxSectionCount) * ::SectionHeaderSize;
  if (headersSize > streamSize)
  {
    return false;
  }

  std::vector<unsigned char> sectionHeaders(maxSectionCount * ::SectionHeaderSize);
  if (stream->Read(sectionHeaders.data(), sectionHeaders.size()) != sectionHeaders.size())
  {
    return false;
  }

  std::vector<Section> sections(maxSectionCount);
  uint64_t splatCount = 0;
  uint64_t fileSize = headersSize;
  for (std::size_t i = 0; i < sections.size(); i++)
  {
    const unsigned char* sectionHeader = sectionHeaders.data() + i * ::SectionHeaderSize;
    const uint32_t positionRange = ::ValueAt<uint32_t>(sectionHeader, 24);

    Section& section = sections[i];
    section.MaxSplatCount = ::ValueAt<uint32_t>(sectionHeader, 4);
    section.BucketSize = ::ValueAt<uint32_t>(sectionHeader, 8);
    section.BucketCount = ::ValueAt<uint32_t>(sectionHeader, 12);
    section.BucketBlockSize = ::ValueAt<float>(sectionHeader, 16);
    section.BucketStorageSize = ::ValueAt<uint16_t>(sectionHeader, 20);
    section.PositionRange = positionRange != 0 ? positionRange : ::DefaultPositionRange;
    section.FullBucketCount = ::ValueAt<uint32_t>(sectionHeader, 32);
    section.PartialBucketCount = ::ValueAt<uint32_t>(sectionHeader, 36);
    section.HarmonicsDegree = ::ValueAt<uint16_t>(sectionHeader, 40);

    if (section.HarmonicsDegree > ::MaxHarmonicsDegree)
    {
      return false;
    }

    if (compressionLevel > 0)
    {
      const uint64_t usedBucketCount =
        static_cast<uint64_t>(section.FullBucketCount) + section.PartialBucketCount;
      if (section.BucketStorageSize != ::BucketCenterSize || section.BucketCount < usedBucketCount)
      {
        return false;
      }
    }

    const uint64_t bucketsSize =
      static_cast<uint64_t>(section.PartialBucketCount) * sizeof(uint32_t) +
      static_cast<uint64_t>(section.BucketCount) * section.BucketStorageSize;
    const uint64_t splatsSize = static_cast<uint64_t>(section.MaxSplatCount) *
      ::SplatSize(compressionLevel, section.HarmonicsDegree);
    section.DataSize = bucketsSize + splatsSize;

    splatCount += section.MaxSplatCount;
    fileSize += section.DataSize;
    if (fileSize > streamSize)
    {
      return false;
    }
  }

  if (splatCount != maxSplatCount || fileSize != streamSize)
  {
    return false;
  }

  layout.CompressionLevel = compressionLevel;
  layout.MinHarmonic = minHarmonic != 0.f ? minHarmonic : ::DefaultMinHarmonic;
  layout.MaxHarmonic = maxHarmonic != 0.f ? maxHarmonic : ::DefaultMaxHarmonic;
  layout.Sections = std::move(sections);
  return true;
}

//----------------------------------------------------------------------------
/**
 * Return the value at the given index of a splat: a float at compression level 0,
 * a 16-bit float otherwise.
 */
float ReadReal(const unsigned char* splat, std::size_t index, int level)
{
  if (level == 0)
  {
    return ::ValueAt<float>(splat, index * sizeof(float));
  }
  else
  {
    return ::HalfToFloat(::ValueAt<uint16_t>(splat, index * sizeof(uint16_t)));
  }
}

//----------------------------------------------------------------------------
/**
 * Return the spherical harmonics value at the given index of the harmonics of a splat.
 * At compression level 2 it is a byte mapped to the range of the layout.
 */
float ReadHarmonic(const unsigned char* harmonics, std::size_t index, const Layout& layout)
{
  if (layout.CompressionLevel == 2)
  {
    const float ratio = harmonics[index] / 255.f;
    return layout.MinHarmonic + ratio * (layout.MaxHarmonic - layout.MinHarmonic);
  }
  else
  {
    return ::ReadReal(harmonics, index, layout.CompressionLevel);
  }
}

//----------------------------------------------------------------------------
/**
 * Return a spherical harmonics value as the byte F3D renders, mapping [-1, 1] to [0, 255].
 */
unsigned char QuantizeHarmonic(float value)
{
  const float scaled = std::round((value + 1.f) / 2.f * 255.f);
  return static_cast<unsigned char>(std::clamp(scaled, 0.f, 255.f));
}

//----------------------------------------------------------------------------
/**
 * Return the index, among the spherical harmonics values of a splat, of a color channel
 * of a coefficient. The 3 coefficients of degree 1 come first, then the 5 of degree 2,
 * each degree storing all its red values, then the green ones, then the blue ones.
 */
std::size_t HarmonicIndex(std::size_t coefficient, std::size_t channel)
{
  if (coefficient < 3)
  {
    return channel * 3 + coefficient;
  }
  else
  {
    return 9 + channel * 5 + (coefficient - 3);
  }
}

//----------------------------------------------------------------------------
/**
 * Name an output array and set its number of components and of tuples.
 */
void InitArray(vtkDataArray* array, const char* name, int components, vtkIdType tuples)
{
  array->SetName(name);
  array->SetNumberOfComponents(components);
  array->SetNumberOfTuples(tuples);
}

//----------------------------------------------------------------------------
/**
 * Decode the splats of a section from its data into splats, starting at tuple firstIndex.
 * Return false if the buckets of the section do not hold all its splats.
 */
bool ReadSection(const unsigned char* data, const Section& section, const Layout& layout,
  vtkIdType firstIndex, Splats& splats)
{
  const int level = layout.CompressionLevel;
  const std::size_t splatSize = ::SplatSize(level, section.HarmonicsDegree);
  const std::size_t harmonicsOffset = ::SplatSize(level, 0);
  const std::size_t colorOffset = harmonicsOffset - 4 * sizeof(uint8_t);
  const double positionFactor = section.BucketBlockSize / 2.0 / section.PositionRange;

  const unsigned char* bucketLengths = data;
  const unsigned char* bucketCenters =
    bucketLengths + section.PartialBucketCount * sizeof(uint32_t);
  const unsigned char* splat =
    bucketCenters + static_cast<std::size_t>(section.BucketCount) * section.BucketStorageSize;

  const uint64_t bucketCount =
    static_cast<uint64_t>(section.FullBucketCount) + section.PartialBucketCount;
  uint64_t nextBucket = 0;
  uint64_t bucketEnd = 0;
  const unsigned char* bucketCenter = nullptr;

  for (uint32_t i = 0; i < section.MaxSplatCount; i++, splat += splatSize)
  {
    const vtkIdType index = firstIndex + i;

    while (level > 0 && i >= bucketEnd)
    {
      if (nextBucket == bucketCount)
      {
        return false;
      }
      const uint64_t partialBucket = nextBucket - section.FullBucketCount;
      bucketEnd += nextBucket < section.FullBucketCount
        ? section.BucketSize
        : ::ValueAt<uint32_t>(bucketLengths, partialBucket * sizeof(uint32_t));
      bucketCenter = bucketCenters + nextBucket * ::BucketCenterSize;
      nextBucket++;
    }

    for (int c = 0; c < 3; c++)
    {
      float coordinate = 0.f;
      if (level == 0)
      {
        coordinate = ::ReadReal(splat, c, level);
      }
      else
      {
        const double offset =
          static_cast<double>(::ValueAt<uint16_t>(splat, c * sizeof(uint16_t))) -
          section.PositionRange;
        const float center = ::ValueAt<float>(bucketCenter, c * sizeof(float));
        coordinate = static_cast<float>(offset * positionFactor + center);
      }
      splats.Position->SetTypedComponent(index, c, coordinate);
      splats.Scale->SetTypedComponent(index, c, ::ReadReal(splat, 3 + c, level));
    }

    for (int c = 0; c < 4; c++)
    {
      splats.Rotation->SetTypedComponent(index, c, ::ReadReal(splat, 6 + c, level));
    }

    splats.Color->SetTypedTuple(index, splat + colorOffset);

    const unsigned char* harmonics = splat + harmonicsOffset;
    for (std::size_t k = 0; k < splats.Harmonics.size(); k++)
    {
      unsigned char color[3];
      for (std::size_t c = 0; c < 3; c++)
      {
        color[c] = ::QuantizeHarmonic(::ReadHarmonic(harmonics, ::HarmonicIndex(k, c), layout));
      }
      splats.Harmonics[k]->SetTypedTuple(index, color);
    }
  }

  return true;
}
}

//----------------------------------------------------------------------------
vtkStandardNewMacro(vtkF3DKSplatReader);

//----------------------------------------------------------------------------
int vtkF3DKSplatReader::RequestData(
  vtkInformation*, vtkInformationVector**, vtkInformationVector* outputVector)
{
  vtkPolyData* output = vtkPolyData::GetData(outputVector);

  vtkSmartPointer<vtkResourceStream> stream;

  if (this->Stream)
  {
    stream = this->Stream;
    assert(this->Stream->SupportSeek());
  }
  else
  {
    vtkNew<vtkFileResourceStream> fileStream;
    fileStream->Open(this->FileName);
    stream = fileStream;
  }

  ::Layout layout;
  if (!::ReadLayout(stream, layout))
  {
    vtkErrorMacro("Invalid KSplat file");
    return 0;
  }

  vtkIdType splatCount = 0;
  int degree = ::MaxHarmonicsDegree;
  for (const ::Section& section : layout.Sections)
  {
    splatCount += section.MaxSplatCount;
    degree = std::min<int>(degree, section.HarmonicsDegree);
  }

  ::Splats splats;
  ::InitArray(splats.Position, "position", 3, splatCount);
  ::InitArray(splats.Scale, "scale", 3, splatCount);
  ::InitArray(splats.Rotation, "rotation", 4, splatCount);
  ::InitArray(splats.Color, "color", 4, splatCount);
  splats.Harmonics.resize(::HarmonicsCount(degree) / 3);
  for (std::size_t i = 0; i < splats.Harmonics.size(); i++)
  {
    splats.Harmonics[i] = vtkSmartPointer<vtkUnsignedCharArray>::New();
    ::InitArray(splats.Harmonics[i], ::HarmonicsNames[i], 3, splatCount);
  }

  vtkIdType firstIndex = 0;
  std::vector<unsigned char> data;
  for (const ::Section& section : layout.Sections)
  {
    data.resize(section.DataSize);
    if (stream->Read(data.data(), data.size()) != data.size() ||
      !::ReadSection(data.data(), section, layout, firstIndex, splats))
    {
      vtkErrorMacro("Invalid KSplat file");
      return 0;
    }
    firstIndex += section.MaxSplatCount;
  }

  vtkNew<vtkPoints> points;
  points->SetDataTypeToFloat();
  points->SetData(splats.Position);
  output->SetPoints(points);

  output->GetPointData()->SetScalars(splats.Color);
  output->GetPointData()->AddArray(splats.Scale);
  output->GetPointData()->AddArray(splats.Rotation);
  for (const auto& array : splats.Harmonics)
  {
    output->GetPointData()->AddArray(array);
  }

  return 1;
}

//----------------------------------------------------------------------------
bool vtkF3DKSplatReader::CanReadFile(vtkResourceStream* stream)
{
  if (!stream)
  {
    return false;
  }

  ::Layout layout;
  return ::ReadLayout(stream, layout);
}
