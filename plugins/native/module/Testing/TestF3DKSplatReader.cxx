#include "vtkF3DKSplatReader.h"

#include <vtkDataArray.h>
#include <vtkExecutive.h>
#include <vtkFileResourceStream.h>
#include <vtkNew.h>
#include <vtkObjectFactory.h>
#include <vtkPointData.h>
#include <vtkPolyData.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>

namespace
{
/**
 * A file stream that stops providing bytes once Limit of them have been read.
 */
class vtkLimitedFileStream : public vtkFileResourceStream
{
public:
  static vtkLimitedFileStream* New();
  vtkTypeMacro(vtkLimitedFileStream, vtkFileResourceStream);

  std::size_t Read(void* buffer, std::size_t bytes) override
  {
    const std::size_t allowed = std::min(bytes, this->Limit);
    this->Limit -= allowed;
    return this->Superclass::Read(buffer, allowed);
  }

  std::size_t Limit = 0;
};
vtkStandardNewMacro(vtkLimitedFileStream);
}

int TestF3DKSplatReader(int vtkNotUsed(argc), char* argv[])
{
  const std::string data = std::string(argv[1]) + "data/";

  if (vtkF3DKSplatReader::CanReadFile(nullptr))
  {
    std::cerr << "Unexpected CanReadFile success with nullptr\n";
    return EXIT_FAILURE;
  }

  vtkNew<vtkFileResourceStream> stream;
  if (!stream->Open((data + "white_rose_l2_sh2.ksplat").c_str()))
  {
    std::cerr << "Cannot open white_rose_l2_sh2.ksplat\n";
    return EXIT_FAILURE;
  }

  if (!vtkF3DKSplatReader::CanReadFile(stream))
  {
    std::cerr << "Unexpected CanReadFile failure\n";
    return EXIT_FAILURE;
  }

  vtkNew<vtkF3DKSplatReader> reader;
  reader->SetStream(stream);
  reader->Update();

  const vtkIdType nbSplats = reader->GetOutput()->GetNumberOfPoints();
  if (nbSplats != 12179)
  {
    std::cerr << "Incorrect number of splats: " << nbSplats << "\n";
    return EXIT_FAILURE;
  }

  if (reader->GetOutput()->GetPointData()->GetArray("sh2p2") == nullptr)
  {
    std::cerr << "Cannot find spherical harmonics\n";
    return EXIT_FAILURE;
  }

  vtkNew<vtkLimitedFileStream> limitedStream;
  if (!limitedStream->Open((data + "white_rose_l2_sh2.ksplat").c_str()))
  {
    std::cerr << "Cannot open white_rose_l2_sh2.ksplat\n";
    return EXIT_FAILURE;
  }

  limitedStream->Limit = 4096;
  if (vtkF3DKSplatReader::CanReadFile(limitedStream))
  {
    std::cerr << "Unexpected CanReadFile success without section headers\n";
    return EXIT_FAILURE;
  }

  struct Failure
  {
    const char* File;
    bool CanRead;
  };
  const Failure failures[] = {
    { "invalid_empty.ksplat", false },
    { "invalid_version.ksplat", false },
    { "invalid_nosection.ksplat", false },
    { "invalid_degree.ksplat", false },
    { "invalid_bucketstorage.ksplat", false },
    { "invalid_nodata.ksplat", false },
    { "invalid_splatcount.ksplat", false },
    { "invalid_buckets.ksplat", true },
  };
  for (const Failure& failure : failures)
  {
    vtkNew<vtkFileResourceStream> failureStream;
    if (!failureStream->Open((data + failure.File).c_str()))
    {
      std::cerr << "Cannot open " << failure.File << "\n";
      return EXIT_FAILURE;
    }

    if (vtkF3DKSplatReader::CanReadFile(failureStream) != failure.CanRead)
    {
      std::cerr << "Unexpected CanReadFile result for " << failure.File << "\n";
      return EXIT_FAILURE;
    }

    vtkNew<vtkF3DKSplatReader> failureReader;
    failureReader->SetStream(failureStream);
    if (failureReader->GetExecutive()->Update())
    {
      std::cerr << "Unexpected Update success for " << failure.File << "\n";
      return EXIT_FAILURE;
    }
  }

  if (!stream->Open((data + "nonfinite.ksplat").c_str()))
  {
    std::cerr << "Cannot open nonfinite.ksplat\n";
    return EXIT_FAILURE;
  }

  vtkNew<vtkF3DKSplatReader> nonFiniteReader;
  nonFiniteReader->SetStream(stream);
  nonFiniteReader->Update();

  vtkDataArray* scale = nonFiniteReader->GetOutput()->GetPointData()->GetArray("scale");
  if (!scale || scale->GetNumberOfTuples() != 1 || !std::isinf(scale->GetComponent(0, 0)) ||
    !std::isnan(scale->GetComponent(0, 1)))
  {
    std::cerr << "Unexpected scale for non finite values\n";
    return EXIT_FAILURE;
  }

  return EXIT_SUCCESS;
}
