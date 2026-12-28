#include <vtkCallbackCommand.h>
#include <vtkCommand.h>
#include <vtkGenericRenderWindowInteractor.h>
#include <vtkNew.h>
#include <vtkRenderWindow.h>
#include <vtkRenderWindowInteractor.h>
#include <vtkRenderer.h>
#include <vtkTestUtilities.h>

#include "vtkF3DInteractorEventRecorder.h"

#include <iostream>

int TestF3DInteractorEventRecorder(int argc, char* argv[])
{
  vtkNew<vtkF3DInteractorEventRecorder> record;
  const vtkNew<vtkRenderWindowInteractor> inter;

  // Test Custom SetInteractorLogic
  record->SetInteractor(nullptr);
  record->SetInteractor(inter);
  record->SetEnabled(1);
  record->SetInteractor(nullptr);

  if (record->GetEnabled() != 0)
  {
    return EXIT_FAILURE;
  }

  vtkNew<vtkGenericRenderWindowInteractor> genericInteractor;
  vtkNew<vtkRenderWindow> window;
  vtkNew<vtkRenderer> renderer;
  window->SetOffScreenRendering(1);
  window->SetSize(300, 300);
  window->AddRenderer(renderer);
  genericInteractor->SetRenderWindow(window);
  genericInteractor->Initialize();

  int startEvents = 0;
  vtkNew<vtkCallbackCommand> startCallback;
  startCallback->SetClientData(&startEvents);
  startCallback->SetCallback(
    [](vtkObject*, unsigned long, void* clientData, void*) { ++*static_cast<int*>(clientData); });
  window->AddObserver(vtkCommand::StartEvent, startCallback);

  record->SetInteractor(genericInteractor);
  genericInteractor->EnableRenderOff();
  genericInteractor->Render();
  bool success = true;
  if (startEvents != 0)
  {
    std::cerr << "Disabled interactor Render emitted " << startEvents
              << " StartEvents, expected 0\n";
    success = false;
  }

  genericInteractor->EnableRenderOn();
  startEvents = 0;
  genericInteractor->Render();
  if (startEvents != 1)
  {
    std::cerr << "Live Render emitted " << startEvents << " StartEvents, expected 1\n";
    success = false;
  }
  record->SetInteractor(nullptr);
  record->SetInteractor(genericInteractor);
  startEvents = 0;
  record->ReadFromInputStringOn();
  record->SetInputString("# StreamVersion 1.2\nRenderEvent 150 200 0 0 0 0 0\n");
  record->Play();
  if (startEvents != 1)
  {
    std::cerr << "Playing a RenderEvent emitted " << startEvents << " StartEvents, expected 1\n";
    success = false;
  }

  record->SetInteractor(nullptr);
  return success ? EXIT_SUCCESS : EXIT_FAILURE;
}
