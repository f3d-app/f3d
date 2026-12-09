#include <vtkNew.h>
#include <vtkObjectFactory.h>
#include <vtkOpenGLRenderWindow.h>
#include <vtkRenderWindow.h>
#include <vtkRenderer.h>

#include "vtkF3DImguiActor.h"

#include <imgui.h>

#include <iostream>

// subclass so the test can drive a frame around SetMouseCursor
class vtkF3DTestImguiActor : public vtkF3DImguiActor
{
public:
  static vtkF3DTestImguiActor* New();
  vtkTypeMacro(vtkF3DTestImguiActor, vtkF3DImguiActor);

  void Start(vtkOpenGLRenderWindow* renWin)
  {
    this->StartFrame(renWin);
  }

  void End(vtkOpenGLRenderWindow* renWin)
  {
    this->EndFrame(renWin);
  }
};

vtkObjectFactoryNewMacro(vtkF3DTestImguiActor);

namespace
{
bool CheckCursor(vtkF3DTestImguiActor* actor, vtkOpenGLRenderWindow* oglWin,
  vtkRenderWindow* renWin, ImGuiMouseCursor imguiCursor, int vtkCursor)
{
  actor->Start(oglWin);
  ImGui::SetMouseCursor(imguiCursor);
  actor->End(oglWin);
  if (renWin->GetCurrentCursor() != vtkCursor)
  {
    std::cerr << "ImGui cursor " << imguiCursor << " set VTK cursor " << renWin->GetCurrentCursor()
              << ", expected " << vtkCursor << "\n";
    return false;
  }
  return true;
}
}

int TestF3DImguiCursor(int argc, char* argv[])
{
  const vtkNew<vtkRenderer> renderer;
  vtkNew<vtkRenderWindow> renWin;
  renWin->AddRenderer(renderer);
  renWin->SetSize(64, 64);
  renWin->OffScreenRenderingOn();
  renWin->Render();

  vtkOpenGLRenderWindow* oglWin = vtkOpenGLRenderWindow::SafeDownCast(renWin);
  if (oglWin == nullptr)
  {
    std::cerr << "Render window is not an OpenGL window\n";
    return EXIT_FAILURE;
  }

  vtkNew<vtkF3DTestImguiActor> actor;

  if (!CheckCursor(actor, oglWin, renWin, ImGuiMouseCursor_ResizeAll, VTK_CURSOR_SIZEALL) ||
    !CheckCursor(actor, oglWin, renWin, ImGuiMouseCursor_ResizeNS, VTK_CURSOR_SIZENS) ||
    !CheckCursor(actor, oglWin, renWin, ImGuiMouseCursor_ResizeEW, VTK_CURSOR_SIZEWE) ||
    !CheckCursor(actor, oglWin, renWin, ImGuiMouseCursor_ResizeNESW, VTK_CURSOR_SIZESW) ||
    !CheckCursor(actor, oglWin, renWin, ImGuiMouseCursor_ResizeNWSE, VTK_CURSOR_SIZESE) ||
    !CheckCursor(actor, oglWin, renWin, ImGuiMouseCursor_Hand, VTK_CURSOR_HAND) ||
    !CheckCursor(actor, oglWin, renWin, ImGuiMouseCursor_Arrow, VTK_CURSOR_ARROW))
  {
    return EXIT_FAILURE;
  }

#ifdef VTK_CURSOR_IBEAM
  if (!CheckCursor(actor, oglWin, renWin, ImGuiMouseCursor_TextInput, VTK_CURSOR_IBEAM))
  {
    return EXIT_FAILURE;
  }
#endif
#ifdef VTK_CURSOR_WAIT
  if (!CheckCursor(actor, oglWin, renWin, ImGuiMouseCursor_Wait, VTK_CURSOR_WAIT))
  {
    return EXIT_FAILURE;
  }
#endif
#ifdef VTK_CURSOR_PROGRESS
  if (!CheckCursor(actor, oglWin, renWin, ImGuiMouseCursor_Progress, VTK_CURSOR_PROGRESS))
  {
    return EXIT_FAILURE;
  }
#endif
#ifdef VTK_CURSOR_NOTALLOWED
  if (!CheckCursor(actor, oglWin, renWin, ImGuiMouseCursor_NotAllowed, VTK_CURSOR_NOTALLOWED))
  {
    return EXIT_FAILURE;
  }
#endif

  actor->Start(oglWin);
  ImGui::SetMouseCursor(ImGuiMouseCursor_None);
  actor->End(oglWin);

  actor->ReleaseGraphicsResources(renWin);

  return EXIT_SUCCESS;
}
