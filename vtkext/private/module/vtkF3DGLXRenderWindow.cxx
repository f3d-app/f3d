#include <vtkObjectFactory.h>
#include <vtkVersion.h>
#include <vtk_glad.h>
#include <vtkglad/include/glad/glx.h>

#include "vtkF3DGLXRenderWindow.h"

#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 5, 20251009)
#include "vtkX11Functions.h"
#else
#include <X11/Xlib.h>
#endif

//------------------------------------------------------------------------------
vtkF3DGLXRenderWindow::vtkF3DGLXRenderWindow() = default;

//------------------------------------------------------------------------------
vtkF3DGLXRenderWindow::~vtkF3DGLXRenderWindow() = default;

//------------------------------------------------------------------------------
vtkF3DGLXRenderWindow* vtkF3DGLXRenderWindow::New()
{
#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 5, 20251009)
  // Check if the X display is available
  vtkX11FunctionsInitialize();

  if (vtkXOpenDisplay == nullptr || vtkXCloseDisplay == nullptr)
  {
    // libX11 cannot be open
    return nullptr;
  }

  Display* dpy = vtkXOpenDisplay(nullptr);
  if (dpy == nullptr)
  {
    // no display available
    return nullptr;
  }
  vtkXCloseDisplay(dpy);

  vtkX11FunctionsFinalize();
#else
  Display* dpy = XOpenDisplay(nullptr);
  if (dpy == nullptr)
  {
    return nullptr;
  }
  XCloseDisplay(dpy);
#endif

  VTK_STANDARD_NEW_BODY(vtkF3DGLXRenderWindow);
}

//------------------------------------------------------------------------------
void vtkF3DGLXRenderWindow::CreateAWindow()
{
  this->vtkXOpenGLRenderWindow::CreateAWindow();

#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 5, 20251009)

  char classStr[4] = "F3D";
  char nameStr[4] = "f3d";
  XClassHint xch;
  xch.res_class = classStr;
  xch.res_name = nameStr;
  vtkXSetClassHint(this->DisplayId, this->WindowId, &xch);

  if (this->Mapped)
  {
    vtkXUnmapWindow(this->DisplayId, this->WindowId);
    vtkXMapWindow(this->DisplayId, this->WindowId);
  }

  vtkXFlush(this->DisplayId);
#endif
}
