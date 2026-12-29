/**
 * @class   vtkF3DPointSplatMapper
 * @brief   Custom F3D gaussian mapper
 *
 * This mapper is used to add a depth sort compute shader pass
 */
#ifndef vtkF3DPointSplatMapper_h
#define vtkF3DPointSplatMapper_h

#include <vtkOpenGLPointGaussianMapper.h>
#include <vtkVersion.h>

class vtkF3DPointSplatMapper : public vtkOpenGLPointGaussianMapper
{
public:
  static vtkF3DPointSplatMapper* New();
  vtkTypeMacro(vtkF3DPointSplatMapper, vtkOpenGLPointGaussianMapper);

#if VTK_VERSION_NUMBER < VTK_VERSION_CHECK(9, 7, 20261216)
  //@{
  /**
   * Use instancing or VTK geometry shader based pipeline.
   * Instancing works on GLES devices but doesn't support depth sorting.
   * Default is true.
   */
  vtkGetMacro(UseInstancing, bool);
  vtkSetMacro(UseInstancing, bool);
  //@}
#endif

protected:
  vtkOpenGLPointGaussianMapperHelper* CreateHelper() override;

#if VTK_VERSION_NUMBER < VTK_VERSION_CHECK(9, 7, 20261216)
private:
  bool UseInstancing = true;
#endif
};

#endif
