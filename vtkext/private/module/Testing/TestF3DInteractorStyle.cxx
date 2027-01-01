#include <vtkCallbackCommand.h>
#include <vtkCamera.h>
#include <vtkCommand.h>
#include <vtkGenericRenderWindowInteractor.h>
#include <vtkNew.h>
#include <vtkRenderWindow.h>

#include "vtkF3DInteractorStyle.h"
#include "vtkF3DRenderer.h"
#include "vtkF3DUserEvents.h"

#ifdef F3D_MODULE_UI
#include "vtkF3DImguiObserver.h"

#include <imgui.h>
#endif

#include <iostream>

int TestF3DInteractorStyle(int, char*[])
{
  vtkNew<vtkF3DRenderer> renderer;
  vtkNew<vtkRenderWindow> window;
  window->SetOffScreenRendering(1);
  window->SetSize(300, 300);
  window->AddRenderer(renderer);

  vtkNew<vtkGenericRenderWindowInteractor> interactor;
  interactor->SetRenderWindow(window);
  vtkNew<vtkF3DInteractorStyle> style;
  interactor->SetInteractorStyle(style);
  interactor->Initialize();
  interactor->SetEventPosition(150, 150);

  int startEvents = 0;
  vtkNew<vtkCallbackCommand> startCallback;
  startCallback->SetClientData(&startEvents);
  startCallback->SetCallback(
    [](vtkObject*, unsigned long, void* clientData, void*) { ++*static_cast<int*>(clientData); });
  window->AddObserver(vtkCommand::StartEvent, startCallback);

  int requestRenderEvents = 0;
  vtkNew<vtkCallbackCommand> requestRenderCallback;
  requestRenderCallback->SetClientData(&requestRenderEvents);
  requestRenderCallback->SetCallback(
    [](vtkObject*, unsigned long, void* clientData, void*) { ++*static_cast<int*>(clientData); });
  style->AddObserver(vtkF3DUserEvents::RequestRenderEvent, requestRenderCallback);

  style->SetDeferWheelRender(true);
  interactor->EnableRenderOff();
  interactor->InvokeEvent(vtkCommand::MouseWheelBackwardEvent);
  if (interactor->GetEnableRender() || startEvents != 0 || requestRenderEvents != 0)
  {
    std::cerr << "Disabled wheel rendering was not respected\n";
    return EXIT_FAILURE;
  }
  interactor->EnableRenderOn();

  double initialPosition[3];
  renderer->GetActiveCamera()->GetPosition(initialPosition);

#ifdef F3D_MODULE_UI
  vtkNew<vtkF3DImguiObserver> ui;
  ui->InstallObservers(interactor);
  ImGuiContext* previousContext = ImGui::GetCurrentContext();
  ImGuiContext* context = ImGui::CreateContext();
  ImGui::SetCurrentContext(context);
  ImGui::GetIO().MousePos = ImVec2(150.f, 149.f);
#endif
  for (int i = 0; i < 10; ++i)
  {
    interactor->InvokeEvent(vtkCommand::MouseWheelForwardEvent);
  }
#ifdef F3D_MODULE_UI
  ImGui::DestroyContext(context);
  ImGui::SetCurrentContext(previousContext);
#endif

  double finalPosition[3];
  renderer->GetActiveCamera()->GetPosition(finalPosition);
  bool success = true;
  if (startEvents != 0)
  {
    std::cerr << "Deferred wheel events emitted " << startEvents << " StartEvents, expected 0\n";
    success = false;
  }
  if (requestRenderEvents != 10)
  {
    std::cerr << "Deferred wheel events emitted " << requestRenderEvents
              << " RequestRenderEvents, expected 10\n";
    success = false;
  }
  if (initialPosition[0] == finalPosition[0] && initialPosition[1] == finalPosition[1] &&
    initialPosition[2] == finalPosition[2])
  {
    std::cerr << "Deferred wheel events did not move the camera\n";
    success = false;
  }
  if (!interactor->GetEnableRender())
  {
    std::cerr << "Deferred wheel events did not restore EnableRender\n";
    success = false;
  }

  style->SetDeferWheelRender(false);
  startEvents = 0;
  requestRenderEvents = 0;
  interactor->InvokeEvent(vtkCommand::MouseWheelBackwardEvent);
  if (startEvents < 1)
  {
    std::cerr << "Immediate wheel event emitted no StartEvent\n";
    success = false;
  }
  if (requestRenderEvents != 0)
  {
    std::cerr << "Immediate wheel event emitted " << requestRenderEvents
              << " RequestRenderEvents, expected 0\n";
    success = false;
  }

  return success ? EXIT_SUCCESS : EXIT_FAILURE;
}
