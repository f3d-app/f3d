/**
 * @class   vtkF3DKSplatReader
 * @brief   Reader for the KSplat file format.
 *
 * KSplat is the format of the GaussianSplats3D viewer for compressed 3D Gaussians.
 * Version 0.1 is supported, with spherical harmonics up to degree 2.
 *
 * @sa https://github.com/mkkellogg/GaussianSplats3D
 */

#ifndef vtkF3DKSplatReader_h
#define vtkF3DKSplatReader_h

#include <vtkAbstractPolyDataReader.h>

class vtkResourceStream;

class vtkF3DKSplatReader : public vtkAbstractPolyDataReader
{
public:
  static vtkF3DKSplatReader* New();
  vtkTypeMacro(vtkF3DKSplatReader, vtkPolyDataAlgorithm);

  /**
   * Return true if, after a quick check of the file headers, it looks like the provided stream
   * can be read. Return false if it is sure it cannot be read as a stream.
   *
   * The format has no magic number, so this checks that the headers are consistent with each
   * other and with the size of the stream.
   */
  static bool CanReadFile(vtkResourceStream* stream);

protected:
  vtkF3DKSplatReader() = default;

  int RequestData(vtkInformation*, vtkInformationVector**, vtkInformationVector*) override;

private:
  vtkF3DKSplatReader(const vtkF3DKSplatReader&) = delete;
  void operator=(const vtkF3DKSplatReader&) = delete;
};

#endif
