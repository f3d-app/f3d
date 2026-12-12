/**
 * @class vtkF3DLinearColorSpaceFilter
 * @brief Converts 16-bit sRGB pixel values to linear colour space
 *
 */

#ifndef vtkF3DLinearColorSpaceFilter_h
#define vtkF3DLinearColorSpaceFilter_h
/// @cond
#include <vtkImageAlgorithm.h>
/// @endcond

#include "vtkextModule.h"

class VTKEXT_EXPORT vtkF3DLinearColorSpaceFilter : public vtkImageAlgorithm
{
public:
  static vtkF3DLinearColorSpaceFilter* New();
  vtkTypeMacro(vtkF3DLinearColorSpaceFilter, vtkImageAlgorithm);

protected:
  vtkF3DLinearColorSpaceFilter() = default;
  ~vtkF3DLinearColorSpaceFilter() override = default;

  int RequestData(vtkInformation*, vtkInformationVector**, vtkInformationVector*) override;

private:
  vtkF3DLinearColorSpaceFilter(const vtkF3DLinearColorSpaceFilter&) = delete;
  void operator=(const vtkF3DLinearColorSpaceFilter&) = delete;
};

#endif
