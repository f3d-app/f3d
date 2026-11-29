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
  // get Image input
  vtkImageData* input = vtkImageData::GetData(inputVector[0]);
  // prepare the output
  vtkImageData* output = vtkImageData::GetData(outputVector);

  if (input == nullptr || output == nullptr)
  {
    return 0;
  }

  // get the type of scalar and if it is different then 16 bit integer (VTK_SHORT &
  // VTK_UNSIGNED_SHORT) it returns the image as an output effictevely skipping it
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

  if (scalarType == VTK_SHORT)
  {
    short* pixels = static_cast<short*>(tempImage->GetScalarPointer());

    // now we iterating scalar components using scalarValues to visit every scalar value in the
    // image to normalize the value (tempValue variable) when dealing with signed Scalar type
    // (VTK_SHORT)
    for (vtkIdType i = 0; i < scalarValues; i++)
    {
      const short value = pixels[i];

      float tempValue;

      if (value >= 0)
      {
        tempValue = static_cast<float>(value) / 32767.0f;
      }
      else
      {
        tempValue = static_cast<float>(value) / 32768.0f;
      }
      // now we transform the value and assign it to tempValue. first we get absolute value for
      // calculations. Then we raise value to the power of 2.2, after that we return the original
      // sign
      tempValue = std::copysign(std::pow(std::abs(tempValue), 2.2f), tempValue);

      if (tempValue >= 0)
      {
        pixels[i] = static_cast<short>(tempValue * 32767.0f);
      }
      else
      {
        pixels[i] = static_cast<short>(tempValue * 32768.0f);
      }
    }
  }
  // here we handle unsigned value hance we don't need those ifs we used before and we can just
  // transform the value.
  if (scalarType == VTK_UNSIGNED_SHORT)
  {
    unsigned short* pixels = static_cast<unsigned short*>(tempImage->GetScalarPointer());
    for (vtkIdType i = 0; i < scalarValues; i++)
    {
      const unsigned short value = pixels[i];

      float tempValue;

      tempValue = static_cast<float>(value) / 65535.0f;
      tempValue = std::pow(tempValue, 2.2f);
      pixels[i] = static_cast<unsigned short>(tempValue * 65535.0f);
    }
  }
  output->ShallowCopy(tempImage);
  return 1;
}
