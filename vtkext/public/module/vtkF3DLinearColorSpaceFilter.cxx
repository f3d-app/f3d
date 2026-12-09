#include "vtkF3DLinearColorSpaceFilter.h"
#include <cmath>
#include <vtkImageData.h>
#include <vtkInformation.h>
#include <vtkInformationVector.h>
#include <vtkNew.h>
#include <vtkObjectFactory.h>
#include <vtkType.h>

vtkStandardNewMacro(vtkF3DLinearColorSpaceFilter);

int vtkF3DLinearColorSpaceFilter::RequestData(
  vtkInformation*, vtkInformationVector** inputVector, vtkInformationVector* outputVector)
{
  vtkImageData* input = vtkImageData::GetData(inputVector[0]);
  vtkImageData* output = vtkImageData::GetData(outputVector);

  if (input == nullptr || output == nullptr)
  {
    return 0;
  }

  // return early if we're not dealing with 16 bit integer type
  const int scalarType = input->GetScalarType();
  if (scalarType != VTK_SHORT && scalarType != VTK_UNSIGNED_SHORT)
  {
    output->ShallowCopy(input);
    return 1;
  }

  // Create temporary image data to work with and assign a copy of the input in it

  vtkNew<vtkImageData> tempImage;
  tempImage->DeepCopy(input);

  // calculating total number of scalars and assigning them to scalarValues
  const vtkIdType scalarValues =
    tempImage->GetNumberOfPoints() * tempImage->GetNumberOfScalarComponents();

  // for signed short we normalize to [-1,+1] and apply the transfer function
  // to the absolute value but keep the sign
  if (scalarType == VTK_SHORT)
  {
    short* pixels = static_cast<short*>(tempImage->GetScalarPointer());

    for (vtkIdType i = 0; i < scalarCount; i++)
    {
      const short value = pixels[i];
      const float normalized = static_cast<float>(value) / (value >= 0 ? 32767.0f : 32768.0f);
      const float fixed = std::copysign(std::pow(std::abs(normalized), 2.2f), normalized);
      pixels[i] = static_cast<short>(fixed * (fixed >= 0 ? 32767.0f : 32768.0f));
    }
  }

  // for unsigned short we normalize to [0,1] and apply the transfer function
  else if (scalarType == VTK_UNSIGNED_SHORT)
  {
    unsigned short* pixels = static_cast<unsigned short*>(tempImage->GetScalarPointer());
    for (vtkIdType i = 0; i < scalarCount; i++)
    {
      const unsigned short value = pixels[i];
      const float normalized = static_cast<float>(value) / 65535.0f;
      const float fixed = std::pow(normalized, 2.2f);
      pixels[i] = static_cast<unsigned short>(fixed * 65535.0f);
    }
  }

  output->ShallowCopy(tempImage);
  return 1;
}
