#include "vtkF3DMetaImporter.h"

#include "F3DLog.h"
#include "vtkF3DGenericImporter.h"
#include "vtkF3DImporter.h"

#include <vtkActorCollection.h>
#include <vtkCallbackCommand.h>
#include <vtkCamera.h>
#include <vtkDataAssembly.h>
#include <vtkDataAssemblyVisitor.h>
#include <vtkDataSetAttributes.h>
#include <vtkDoubleArray.h>
#include <vtkImageData.h>
#include <vtkInformation.h>
#include <vtkInformationIntegerKey.h>
#include <vtkLight.h>
#include <vtkLightCollection.h>
#include <vtkLightKit.h>
#include <vtkObjectFactory.h>
#include <vtkPointData.h>
#include <vtkPolyData.h>
#include <vtkRenderWindow.h>
#include <vtkRendererCollection.h>
#include <vtkShadowMapBakerPass.h>
#include <vtkShadowMapPass.h>
#include <vtkSmartPointer.h>
#include <vtkTexture.h>
#include <vtkUnsignedIntArray.h>
#include <vtkVersion.h>

#include <cassert>
#include <cmath>
#include <iostream>
#include <numeric>
#include <vector>

namespace
{

struct FlatNode
{
  int ImporterIndex = -1;
  int AssemblyNodeId = -1;
  int ParentId = -1;
  int Level = 0;
};

/**
 * Recursively append the subtree rooted at `assemblyNodeId` to `flatNodes`, in depth-first
 * pre-order so that a parent is always appended before its children, which makes the index of
 * a node in `flatNodes` a usable identifier.
 */
void FlattenAssembly(vtkDataAssembly* assembly, int assemblyNodeId, int importerIndex, int parentId,
  int level, std::vector<FlatNode>& flatNodes)
{
  const int nodeId = static_cast<int>(flatNodes.size());
  flatNodes.emplace_back(FlatNode{ importerIndex, assemblyNodeId, parentId, level });

  const int numberOfChildren = assembly->GetNumberOfChildren(assemblyNodeId);
  for (int childIndex = 0; childIndex < numberOfChildren; childIndex++)
  {
    ::FlattenAssembly(assembly, assembly->GetChild(assemblyNodeId, childIndex), importerIndex,
      nodeId, level + 1, flatNodes);
  }
}

/**
 * Recursively set the `f3d_visible` attribute of the subtree rooted at `assemblyNodeId`.
 * It will also add (or remove) a `ACTOR_HIDDEN()` information key on nodes associated with actors.
 */
void SetSubtreeVisibility(
  vtkDataAssembly* assembly, int assemblyNodeId, vtkActorCollection* actors, bool visible)
{
  assembly->SetAttribute(assemblyNodeId, "f3d_visible", visible ? 1 : 0);

  const int flatActorIndex = assembly->GetAttributeOrDefault(assemblyNodeId, "flat_actor_id", -1);
  if (flatActorIndex >= 0)
  {
    vtkActor* actor = vtkActor::SafeDownCast(actors->GetItemAsObject(flatActorIndex));
    vtkSmartPointer<vtkInformation> keys = actor->GetPropertyKeys();

    if (!keys)
    {
      keys = vtkSmartPointer<vtkInformation>::New();
      actor->SetPropertyKeys(keys);
    }

    if (visible)
    {
      keys->Remove(vtkF3DMetaImporter::ACTOR_HIDDEN());
    }
    else
    {
      keys->Set(vtkF3DMetaImporter::ACTOR_HIDDEN(), 1);
    }
  }

  const int numberOfChildren = assembly->GetNumberOfChildren(assemblyNodeId);
  for (int childIndex = 0; childIndex < numberOfChildren; childIndex++)
  {
    ::SetSubtreeVisibility(
      assembly, assembly->GetChild(assemblyNodeId, childIndex), actors, visible);
  }
}

/**
 * Sets the `f3d_collapsed` attribute on nodes which have
 * all their children unnamed or named the same as themselves.
 * Allows to make the tree more compact on load by collapsing subtrees
 * that don't contain any meaningful user-provided labels.
 */
class vtkF3DCollapseOnLoadVisitor : public vtkDataAssemblyVisitor
{
public:
  static vtkF3DCollapseOnLoadVisitor* New();
  vtkTypeMacro(vtkF3DCollapseOnLoadVisitor, vtkDataAssemblyVisitor);

protected:
  void SetAttr(int nodeid, bool val)
  {
    vtkDataAssembly* mutableAssembly = const_cast<vtkDataAssembly*>(this->GetAssembly());
    mutableAssembly->SetAttribute(nodeid, "f3d_collapsed", val ? 1 : 0);
  }
  bool GetAttr(int nodeid)
  {
    return this->GetAssembly()->GetAttributeOrDefault(nodeid, "f3d_collapsed", 0) != 0;
  }

  void Visit(int nodeid) override
  {
    // don't collapse the root node
    if (nodeid == this->GetAssembly()->GetRootNode())
    {
      return;
    }

    const int numberOfChildren = this->GetAssembly()->GetNumberOfChildren(nodeid);
    std::vector<int> childrenIds;
    childrenIds.reserve(static_cast<size_t>(numberOfChildren));
    for (int childIndex = 0; childIndex < numberOfChildren; childIndex++)
    {
      childrenIds.emplace_back(this->GetAssembly()->GetChild(nodeid, childIndex));
    }

    const auto allChildrenAreUnnamed = [&]()
    {
      return std::ranges::none_of(
        childrenIds, [&](int id) { return this->GetAssembly()->HasAttribute(id, "label"); });
    };

    const auto allChildrenHaveSameNameAsNode = [&]()
    {
      const std::string_view nodeName =
        this->GetAssembly()->GetAttributeOrDefault(nodeid, "label", "");
      return std::ranges::all_of(childrenIds, [&](int id)
        { return nodeName == this->GetAssembly()->GetAttributeOrDefault(id, "label", ""); });
    };

    if (allChildrenAreUnnamed() || allChildrenHaveSameNameAsNode())
    {
      this->SetAttr(nodeid, true);
    }
  }

  void EndSubTree(int nodeid) override
  {
    // after all descendents have been visited, unset the attr if not all children have it set
    if (this->GetAttr(nodeid))
    {
      const int numberOfChildren = this->GetAssembly()->GetNumberOfChildren(nodeid);
      for (int childIndex = 0; childIndex < numberOfChildren; childIndex++)
      {
        if (!GetAttr(this->GetAssembly()->GetChild(nodeid, childIndex)))
        {
          this->SetAttr(nodeid, false);
          break;
        }
      }
    }
  }
};
vtkStandardNewMacro(vtkF3DCollapseOnLoadVisitor);
}

//----------------------------------------------------------------------------
struct vtkF3DMetaImporter::Internals
{
  // Actors related vectors
  std::vector<vtkF3DMetaImporter::ColoringStruct> ColoringActorsAndMappers;
  std::vector<vtkF3DMetaImporter::NormalGlyphsStruct> NormalGlyphsActorsAndMappers;
  std::vector<vtkF3DMetaImporter::PointSpritesStruct> PointSpritesActorsAndMappers;
  std::vector<vtkF3DMetaImporter::VolumeStruct> VolumePropsAndMappers;

  std::vector<vtkF3DMetaImporter::ImporterInfo> Importers;

  std::vector<::FlatNode> FlatNodes;

  std::optional<vtkIdType> CameraIndex;
  vtkBoundingBox GeometryBoundingBox;
  vtkTimeStamp ColoringInfoTime;
  vtkTimeStamp UpdateTime;

  F3DColoringInfoHandler ColoringInfoHandler;

  double VirtualCameraOrbitPeriod = 0.0;
  double VirtualCameraAngle = 0.0;
  bool VirtualCameraNeedsUpdate = false;
  bool VirtualAnimationEnabled = false;

  bool HasVirtualCamera() const
  {
    return this->VirtualCameraOrbitPeriod != 0.0;
  }

  bool IsVirtualAnimation(vtkIdType animationIndex) const
  {
    return this->HasVirtualCamera() && animationIndex == 0;
  }

  vtkIdType VirtualAnimationCount() const
  {
    return this->HasVirtualCamera() ? 1 : 0;
  }
};

//----------------------------------------------------------------------------
vtkStandardNewMacro(vtkF3DMetaImporter);

//----------------------------------------------------------------------------
vtkInformationKeyMacro(vtkF3DMetaImporter, ACTOR_HIDDEN, Integer);

//----------------------------------------------------------------------------
vtkF3DMetaImporter::vtkF3DMetaImporter()
  : Pimpl(new Internals())
{
}

//----------------------------------------------------------------------------
vtkF3DMetaImporter::~vtkF3DMetaImporter()
{
  // XXX by doing this we ensure ~vtkImporter does not delete it
  // As we have our own way of handling renderer lifetime
  this->Renderer = nullptr;
}

//----------------------------------------------------------------------------
void vtkF3DMetaImporter::Clear()
{
  this->Pimpl->Importers.clear();
  this->Pimpl->FlatNodes.clear();
  this->Pimpl->GeometryBoundingBox.Reset();
  this->ActorCollection->RemoveAllItems();
  this->Pimpl->ColoringActorsAndMappers.clear();
  this->Pimpl->PointSpritesActorsAndMappers.clear();
  this->Pimpl->VolumePropsAndMappers.clear();
  this->Pimpl->ColoringInfoHandler.ClearColoringInfo();
  this->Modified();
}

//----------------------------------------------------------------------------
void vtkF3DMetaImporter::AddImporter(
  const std::pair<std::string, vtkSmartPointer<vtkImporter>>& importer)
{
  this->Pimpl->Importers.emplace_back(vtkF3DMetaImporter::ImporterInfo{
    importer.first, importer.second, false, vtkSmartPointer<vtkDataAssembly>::New() });
  this->Modified();

  // Add a progress event observer
  vtkNew<vtkCallbackCommand> progressCallback;
  progressCallback->SetClientData(this);
  progressCallback->SetCallback(
    [](vtkObject* const caller, unsigned long, void* clientData, void* callData)
    {
      vtkF3DMetaImporter* self = static_cast<vtkF3DMetaImporter*>(clientData);
      const double progress = *static_cast<double*>(callData);
      double actualProgress = 0.0;
      for (size_t i = 0; i < self->Pimpl->Importers.size(); i++)
      {
        if (self->Pimpl->Importers[i].Importer == caller)
        {
          // XXX: This does not consider that some importer may already have been updated
          // or that some importers may take much longer than other.
          actualProgress = (i + progress) / self->Pimpl->Importers.size();
        }
      }
      self->InvokeEvent(vtkCommand::ProgressEvent, &actualProgress);
    });
  importer.second->AddObserver(vtkCommand::ProgressEvent, progressCallback);
}

//----------------------------------------------------------------------------
const vtkBoundingBox& vtkF3DMetaImporter::GetGeometryBoundingBox()
{
  return this->Pimpl->GeometryBoundingBox;
}

//----------------------------------------------------------------------------
const std::vector<vtkF3DMetaImporter::ColoringStruct>&
vtkF3DMetaImporter::GetColoringActorsAndMappers()
{
  return this->Pimpl->ColoringActorsAndMappers;
}

//----------------------------------------------------------------------------
const std::vector<vtkF3DMetaImporter::NormalGlyphsStruct>&
vtkF3DMetaImporter::GetNormalGlyphsActorsAndMappers()
{
  return this->Pimpl->NormalGlyphsActorsAndMappers;
}

//----------------------------------------------------------------------------
const std::vector<vtkF3DMetaImporter::PointSpritesStruct>&
vtkF3DMetaImporter::GetPointSpritesActorsAndMappers()
{
  return this->Pimpl->PointSpritesActorsAndMappers;
}

//----------------------------------------------------------------------------
const std::vector<vtkF3DMetaImporter::VolumeStruct>& vtkF3DMetaImporter::GetVolumePropsAndMappers()
{
  return this->Pimpl->VolumePropsAndMappers;
}

//----------------------------------------------------------------------------
int vtkF3DMetaImporter::GetImporterInfoCount()
{
  return static_cast<int>(this->Pimpl->Importers.size());
}

//----------------------------------------------------------------------------
const vtkF3DMetaImporter::ImporterInfo& vtkF3DMetaImporter::GetImporterInfo(int index)
{
  return this->Pimpl->Importers[index];
}

//----------------------------------------------------------------------------
const char* vtkF3DMetaImporter::GetNodeLabel(const vtkDataAssembly* assembly, int assemblyNodeId)
{
  const char* defaultLabel =
    assembly->GetNumberOfChildren(assemblyNodeId) > 0 ? "<group>" : "<object>";
  return assembly->GetAttributeOrDefault(assemblyNodeId, "label", defaultLabel);
}

//----------------------------------------------------------------------------
std::vector<vtkF3DMetaImporter::NodeInfo> vtkF3DMetaImporter::GetSceneHierarchyNodes() const
{
  std::vector<vtkF3DMetaImporter::NodeInfo> hierarchy;
  hierarchy.reserve(this->Pimpl->FlatNodes.size());

  for (size_t i = 0; i < this->Pimpl->FlatNodes.size(); i++)
  {
    const ::FlatNode& flatNode = this->Pimpl->FlatNodes[i];
    const vtkDataAssembly* assembly = this->Pimpl->Importers[flatNode.ImporterIndex].DataAssembly;
    const int nodeId = flatNode.AssemblyNodeId;

    hierarchy.emplace_back(vtkF3DMetaImporter::NodeInfo{ static_cast<int>(i), flatNode.ParentId,
      flatNode.Level, vtkF3DMetaImporter::GetNodeLabel(assembly, nodeId),
      assembly->GetAttributeOrDefault(nodeId, "f3d_visible", 1) != 0,
      assembly->GetNumberOfChildren(nodeId) > 0,
      assembly->GetAttributeOrDefault(nodeId, "f3d_collapsed", 0) != 0 });
  }

  return hierarchy;
}

//----------------------------------------------------------------------------
bool vtkF3DMetaImporter::SetNodeVisibility(int nodeId, bool visible)
{
  if (nodeId < 0 || nodeId >= static_cast<int>(this->Pimpl->FlatNodes.size()))
  {
    return false;
  }

  const ::FlatNode& flatNode = this->Pimpl->FlatNodes[nodeId];
  this->SetAssemblyNodeVisibility(flatNode.ImporterIndex, flatNode.AssemblyNodeId, visible);
  return true;
}

//----------------------------------------------------------------------------
void vtkF3DMetaImporter::SetAssemblyNodeVisibility(
  int importerIndex, int assemblyNodeId, bool visible)
{
  assert(importerIndex >= 0 && importerIndex < static_cast<int>(this->Pimpl->Importers.size()));
  const vtkF3DMetaImporter::ImporterInfo& info = this->Pimpl->Importers[importerIndex];

  ::SetSubtreeVisibility(
    info.DataAssembly, assemblyNodeId, info.Importer->GetImportedActors(), visible);
}

//----------------------------------------------------------------------------
bool vtkF3DMetaImporter::Update()
{
  assert(this->RenderWindow);
  this->Renderer = this->RenderWindow->GetRenderers()->GetFirstRenderer();
  assert(this->Renderer);

  vtkIdType localCameraIndex = -1;

  this->Pimpl->UpdateTime.Modified();

  if (this->Pimpl->CameraIndex.has_value())
  {
    if (this->Pimpl->CameraIndex < 0)
    {
      F3DLog::Print(F3DLog::Severity::Warning,
        "Invalid camera index: " + std::to_string(this->Pimpl->CameraIndex.value()) +
          ". Camera may be incorrect.");
    }
    localCameraIndex = this->Pimpl->CameraIndex.value();
  }

  for (auto& importerInfo : this->Pimpl->Importers)
  {
    vtkImporter* importer = importerInfo.Importer;

    // Importer has already been updated
    if (importerInfo.Updated)
    {
      localCameraIndex -= importer->GetNumberOfCameras();
      continue;
    }

    importer->SetRenderWindow(this->RenderWindow);

    // This is required to avoid updating two times
    // but may cause a warning in VTK
    if (localCameraIndex >= 0)
    {
      importer->SetCamera(localCameraIndex);
    }

    if (!importer->Update())
    {
      return false;
    }

    localCameraIndex -= importer->GetNumberOfCameras();

    vtkActorCollection* actorCollection = importer->GetImportedActors();

    // copy the scene hierarchy if it exists, or create a generic one otherwise
    if (importer->GetSceneHierarchy() != nullptr)
    {
      importerInfo.DataAssembly->DeepCopy(importer->GetSceneHierarchy());
    }
    else
    {
      // add one node per actor
      for (int actorIndex = 0; actorIndex < actorCollection->GetNumberOfItems(); actorIndex++)
      {
        const std::string actorName = "object" + std::to_string(actorIndex);
        const int nodeid = importerInfo.DataAssembly->AddNode(
          actorName.c_str(), importerInfo.DataAssembly->GetRootNode());
        importerInfo.DataAssembly->SetAttribute(nodeid, "flat_actor_id", actorIndex);
      }
    }

    importerInfo.DataAssembly->SetAttribute(
      vtkDataAssembly::GetRootNode(), "label", importerInfo.Name.c_str());

    // Mark hidden objects for the renderer
    for (const int nodeId : importerInfo.DataAssembly->SelectNodes({ "//*[@f3d_visible='0']" }))
    {
      ::SetSubtreeVisibility(importerInfo.DataAssembly, nodeId, actorCollection, false);
    }

    const vtkNew<::vtkF3DCollapseOnLoadVisitor> visitor;
    importerInfo.DataAssembly->Visit(vtkDataAssembly::GetRootNode(), visitor);
    // Unset the attr on all nodes which have an ancestor that has it already.
    // This avoids having to expand the collapsed levels one by one.
    const std::string xpath = "//*[@f3d_collapsed='1']//*[@f3d_collapsed='1']";
    for (const int nodeid : importerInfo.DataAssembly->SelectNodes({ xpath }))
    {
      importerInfo.DataAssembly->SetAttribute(nodeid, "f3d_collapsed", 0);
    }

    // Recover generic importer if any (for indexed access to points/image)
    vtkF3DGenericImporter* genericImporter = vtkF3DGenericImporter::SafeDownCast(importer);
    vtkIdType actorIndex = 0;

    vtkCollectionSimpleIterator ait;
    actorCollection->InitTraversal(ait);
    while (vtkActor* actor = actorCollection->GetNextActor(ait))
    {
      // Check for actor's poly data mapper, skip if none exists
      vtkPolyDataMapper* pdMapper = vtkPolyDataMapper::SafeDownCast(actor->GetMapper());
      if (pdMapper == nullptr)
      {
        F3DLog::Print(
          F3DLog::Severity::Warning, "Actor has no mapped poly data and will not be rendered.");
        continue;
      }

      // Add to the actor collection
      this->ActorCollection->AddItem(actor);

      vtkPolyData* surface = pdMapper->GetInput();

      // On GLES, 16-bits attributes are not widely supported, which is used for joint indices.
      // So we convert them to 32-bits attributes, which is supported everywhere.
#ifdef F3D_USE_GLES
      vtkDataArray* jointsArray = surface->GetPointData()->GetArray("JOINTS_0");
      if (jointsArray != nullptr &&
        (jointsArray->GetDataType() == VTK_SHORT ||
          jointsArray->GetDataType() == VTK_UNSIGNED_SHORT))
      {
        vtkNew<vtkUnsignedIntArray> joints;
        joints->DeepCopy(jointsArray);
        joints->SetName("JOINTS_0");
        surface->GetPointData()->AddArray(joints);
      }
#endif

      // convert to PBR materials if needed
      // this should be moved elsewhere, see https://github.com/f3d-app/f3d/issues/2995
      if (!genericImporter && actor->GetProperty()->GetInterpolation() != VTK_PBR)
      {
        // get texture
        vtkSmartPointer<vtkTexture> diffuseTex = actor->GetTexture();
        if (!diffuseTex)
        {
          diffuseTex = actor->GetProperty()->GetTexture("diffuseTex");
        }
        if (diffuseTex)
        {
          diffuseTex->UseSRGBColorSpaceOn();
          diffuseTex->SetColorModeToDirectScalars();
        }

        if (actor->GetProperty()->GetLighting())
        {
          actor->GetProperty()->SetInterpolationToPBR();

          // Convert to linear space
          auto toLinear = [](double c) { return std::pow(c, 2.2); };
          double diffuseColor[3];
          actor->GetProperty()->GetDiffuseColor(diffuseColor);
          actor->GetProperty()->SetDiffuseColor(
            toLinear(diffuseColor[0]), toLinear(diffuseColor[1]), toLinear(diffuseColor[2]));

          // restore diffuse/specular to 1 and ambient to 0
          actor->GetProperty()->SetSpecular(1.0);
          actor->GetProperty()->SetDiffuse(1.0);
          actor->GetProperty()->SetAmbient(0.0);

          if (diffuseTex)
          {
            actor->SetTexture(nullptr);
            actor->GetProperty()->SetColor(1.0, 1.0, 1.0);
            actor->GetProperty()->SetBaseColorTexture(diffuseTex);
            actor->GetProperty()->SetTexture("diffuseTex", nullptr);
          }
        }
      }

      // Increase bounding box size if needed
      double bounds[6];
      surface->GetBounds(bounds);
      this->Pimpl->GeometryBoundingBox.AddBounds(bounds);

      // Create and configure coloring actors
      this->Pimpl->ColoringActorsAndMappers.emplace_back(vtkF3DMetaImporter::ColoringStruct(actor));
      vtkF3DMetaImporter::ColoringStruct& cs = this->Pimpl->ColoringActorsAndMappers.back();
      cs.Mapper->SetInputData(surface);
      this->Renderer->AddActor(cs.Actor);
      cs.Actor->VisibilityOff();

      vtkPolyData* points = surface;
      if (genericImporter)
      {
        // Use indexed accessor for composite support
        points = genericImporter->GetImportedPoints(actorIndex);
      }

      // Create and configure normal glyph actors
      this->Pimpl->NormalGlyphsActorsAndMappers.emplace_back(
        vtkF3DMetaImporter::NormalGlyphsStruct(actor, importer));
      vtkF3DMetaImporter::NormalGlyphsStruct& ngs =
        this->Pimpl->NormalGlyphsActorsAndMappers.back();

      ngs.InputDataHasNormals = points->GetPointData()->GetNormals() != nullptr;

      if (ngs.InputDataHasNormals)
      {
        ngs.GlyphMapper->SetInputData(points);
        ngs.GlyphMapper->SetOrientationModeToDirection();
        ngs.GlyphMapper->SetOrientationArray(vtkDataSetAttributes::NORMALS);
        ngs.GlyphMapper->ScalingOn();
        ngs.Actor->SetMapper(ngs.GlyphMapper);
        this->Renderer->AddActor(ngs.Actor);
        ngs.Actor->VisibilityOff();
        ngs.Actor->GetProperty()->SetInterpolationToPBR();
        ngs.Actor->GetProperty()->SetRoughness(0.3);
        ngs.Actor->GetProperty()->RenderLinesAsTubesOn();
      }

      // Create and configure point sprites actors
      this->Pimpl->PointSpritesActorsAndMappers.emplace_back(
        vtkF3DMetaImporter::PointSpritesStruct(actor, importer));
      vtkF3DMetaImporter::PointSpritesStruct& pss =
        this->Pimpl->PointSpritesActorsAndMappers.back();

      pss.Mapper->SetInputData(points);
      this->Renderer->AddActor(pss.Actor);
      pss.Actor->VisibilityOff();

      // copy anisotropic settings from the original actor's mapper if available
      vtkPointGaussianMapper* originalSplatMapper =
        vtkPointGaussianMapper::SafeDownCast(pss.OriginalActor->GetMapper());
      if (originalSplatMapper)
      {
        pss.Mapper->SetAnisotropic(originalSplatMapper->GetAnisotropic());
        pss.Mapper->SetScaleArray(originalSplatMapper->GetScaleArray());
        pss.Mapper->SetRotationArray(originalSplatMapper->GetRotationArray());

        // Remove VTK SH support from the original splat mapper to avoid conflicts with the point
        // sprites mapper https://gitlab.kitware.com/vtk/vtk/-/merge_requests/14246
#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 7, 20261222)
        originalSplatMapper->SetSHDegree1Array(nullptr);
        originalSplatMapper->SetSHDegree2Array(nullptr);
        originalSplatMapper->SetSHDegree3Array(nullptr);
#endif
      }

#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 7, 20261016)
      // the point mapper doesn't support shadows, so we exclude it from shadow receivers
      const vtkNew<vtkInformation> keys;
      pss.Actor->SetPropertyKeys(keys);
      pss.Actor->GetPropertyKeys()->Set(vtkShadowMapPass::RECEIVER(), 0);
#endif

      // Create and configure volume props
      if (genericImporter)
      {
        vtkImageData* image = genericImporter->GetImportedImage(actorIndex);
        if (image)
        {
          // XXX: Note that creating this struct takes some time
          this->Pimpl->VolumePropsAndMappers.emplace_back(vtkF3DMetaImporter::VolumeStruct(actor));
          vtkF3DMetaImporter::VolumeStruct& vs = this->Pimpl->VolumePropsAndMappers.back();
          vs.Mapper->SetInputData(image);
          this->Renderer->AddVolume(vs.Prop);
          vs.Prop->VisibilityOff();
        }
      }

      actorIndex++;
    }

    importerInfo.Updated = true;
  }

  // Add a light kit if there's no active light
  vtkLightCollection* lc = this->Renderer->GetLights();
  vtkLight* light;
  bool hasActiveLight = false;
  vtkCollectionSimpleIterator it;
  for (lc->InitTraversal(it); (light = lc->GetNextLight(it));)
  {
    if (light->GetSwitch())
    {
      hasActiveLight = true;
      break;
    }
  }

  if (!hasActiveLight)
  {
    vtkLightCollection* lights = this->Renderer->GetLights();

    [[maybe_unused]] const int offset = lights->GetNumberOfItems();

    vtkNew<vtkLightKit> lightKit;
    lightKit->AddLightsToRenderer(this->Renderer);

#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 7, 20261016)
    // the first light is a headlight so it doesn't cast shadow, the key doesn't matter
    // the second light is the key light, that's the one that will cast shadows
    // the 3 last lights are minor lights, so let's disable shadows for them
    for (int i = offset + 2; i < lights->GetNumberOfItems(); i++)
    {
      vtkLight* newLight = vtkLight::SafeDownCast(lights->GetItemAsObject(i));
      vtkNew<vtkInformation> info;
      info->Set(vtkShadowMapBakerPass::CAST_SHADOWS(), 0);
      newLight->SetInformation(info);
    }
#endif
  }

  if (localCameraIndex > 0)
  {
    // Here we know that CameraIndex has a value
    F3DLog::Print(F3DLog::Severity::Warning,
      "Camera index " + std::to_string(this->Pimpl->CameraIndex.value()) +
        " is higher than the number of available camera in the files. Camera may be incorrect.");
  }

  // Flatten the hierarchy of all importers, previously assigned node ids are preserved as
  // importers are only ever appended
  this->Pimpl->FlatNodes.clear();
  for (size_t i = 0; i < this->Pimpl->Importers.size(); i++)
  {
    ::FlattenAssembly(this->Pimpl->Importers[i].DataAssembly, vtkDataAssembly::GetRootNode(),
      static_cast<int>(i), -1, 0, this->Pimpl->FlatNodes);
  }

  // XXX: UpdateStatus is not set, but libf3d does not use it
  return true;
}

//----------------------------------------------------------------------------
std::string vtkF3DMetaImporter::GetOutputsDescription()
{
  std::string description =
    "Number of files: " + std::to_string(this->Pimpl->Importers.size()) + "\n";
  description +=
    "Number of actors: " + std::to_string(this->ActorCollection->GetNumberOfItems()) + "\n";
  description += std::accumulate(this->Pimpl->Importers.begin(), this->Pimpl->Importers.end(),
    std::string(), [](const std::string& a, const auto& importerInfo)
    { return a + "----------\n" + importerInfo.Importer->GetOutputsDescription(); });
  return description;
}

//----------------------------------------------------------------------------
vtkF3DImporter::AnimationSupportLevel vtkF3DMetaImporter::GetAnimationSupportLevel()
{
  vtkImporter::AnimationSupportLevel levelAccum = this->Pimpl->HasVirtualCamera()
    ? vtkImporter::AnimationSupportLevel::UNIQUE
    : vtkImporter::AnimationSupportLevel::NONE;
  for (const auto& importerInfo : this->Pimpl->Importers)
  {
    const AnimationSupportLevel level = importerInfo.Importer->GetAnimationSupportLevel();
    switch (level)
    {
      case vtkImporter::AnimationSupportLevel::NONE:
        // Nothing to do, levelAccum is not impacted
        break;
      case vtkImporter::AnimationSupportLevel::UNIQUE:
        switch (levelAccum)
        {
          case vtkImporter::AnimationSupportLevel::NONE:
            // UNIQUE + NONE = UNIQUE
            levelAccum = vtkImporter::AnimationSupportLevel::UNIQUE;
            break;
          case vtkImporter::AnimationSupportLevel::UNIQUE:
            // UNIQUE + UNIQUE = MULTI
            levelAccum = vtkImporter::AnimationSupportLevel::MULTI;
            break;
          default:
            // Other values have no impact on levelAccum
            break;
        }
        break;
      case vtkImporter::AnimationSupportLevel::SINGLE:
        // SINGLE + Any = SINGLE
        levelAccum = vtkImporter::AnimationSupportLevel::SINGLE;
        break;
      case vtkImporter::AnimationSupportLevel::MULTI:
        // MULTI + SINGLE = SINGLE
        // MULTI + Anything else = MULTI
        levelAccum = levelAccum == vtkImporter::AnimationSupportLevel::SINGLE
          ? vtkImporter::AnimationSupportLevel::SINGLE
          : vtkImporter::AnimationSupportLevel::MULTI;
        break;
    }
  }
  return levelAccum;
}

//----------------------------------------------------------------------------
vtkIdType vtkF3DMetaImporter::GetNumberOfAnimations()
{
  // Importer->GetNumberOfAnimations() can be -1 if animation support is not implemented in the
  // importer
  return std::accumulate(this->Pimpl->Importers.begin(), this->Pimpl->Importers.end(),
    this->Pimpl->VirtualAnimationCount(),
    [](vtkIdType a, const auto& importerInfo)
    {
      const vtkIdType nAnim = importerInfo.Importer->GetNumberOfAnimations();
      a += nAnim >= 0 ? nAnim : 0;
      return a;
    });
}

//----------------------------------------------------------------------------
std::string vtkF3DMetaImporter::GetAnimationName(vtkIdType animationIndex)
{
  if (this->Pimpl->IsVirtualAnimation(animationIndex))
  {
    return "Camera Orbit";
  }

  // Importer->GetNumberOfAnimations() can be -1 if animation support is not implemented in the
  // importer
  vtkIdType localAnimationIndex = animationIndex - this->Pimpl->VirtualAnimationCount();
  for (const auto& importerInfo : this->Pimpl->Importers)
  {
    vtkIdType nAnim = importerInfo.Importer->GetNumberOfAnimations();
    if (nAnim < 0)
    {
      nAnim = 0;
    }

    if (localAnimationIndex < nAnim)
    {
      std::string name = importerInfo.Importer->GetAnimationName(localAnimationIndex);
      if (name.empty())
      {
        name = "unnamed_" + std::to_string(animationIndex);
      }
      return name;
    }
    else
    {
      localAnimationIndex -= nAnim;
    }
  }
  return "";
}

//----------------------------------------------------------------------------
void vtkF3DMetaImporter::EnableAnimation(vtkIdType animationIndex)
{
  if (this->Pimpl->IsVirtualAnimation(animationIndex))
  {
    this->Pimpl->VirtualAnimationEnabled = true;
    return;
  }

  vtkIdType localAnimationIndex = animationIndex - this->Pimpl->VirtualAnimationCount();
  for (const auto& importerInfo : this->Pimpl->Importers)
  {
    vtkIdType nAnim = importerInfo.Importer->GetNumberOfAnimations();
    if (nAnim < 0)
    {
      nAnim = 0;
    }

    if (localAnimationIndex < nAnim)
    {
      importerInfo.Importer->EnableAnimation(localAnimationIndex);
      return;
    }
    else
    {
      localAnimationIndex -= nAnim;
    }
  }
}

//----------------------------------------------------------------------------
void vtkF3DMetaImporter::DisableAnimation(vtkIdType animationIndex)
{
  if (this->Pimpl->IsVirtualAnimation(animationIndex))
  {
    this->Pimpl->VirtualAnimationEnabled = false;
    return;
  }

  vtkIdType localAnimationIndex = animationIndex - this->Pimpl->VirtualAnimationCount();
  for (const auto& importerInfo : this->Pimpl->Importers)
  {
    vtkIdType nAnim = importerInfo.Importer->GetNumberOfAnimations();
    if (nAnim < 0)
    {
      nAnim = 0;
    }

    if (localAnimationIndex < nAnim)
    {
      importerInfo.Importer->DisableAnimation(localAnimationIndex);
      return;
    }
    else
    {
      localAnimationIndex -= nAnim;
    }
  }
}

//----------------------------------------------------------------------------
bool vtkF3DMetaImporter::IsAnimationEnabled(vtkIdType animationIndex)
{
  if (this->Pimpl->IsVirtualAnimation(animationIndex))
  {
    return this->Pimpl->VirtualAnimationEnabled;
  }

  vtkIdType localAnimationIndex = animationIndex - this->Pimpl->VirtualAnimationCount();
  for (const auto& importerInfo : this->Pimpl->Importers)
  {
    vtkIdType nAnim = importerInfo.Importer->GetNumberOfAnimations();
    if (nAnim < 0)
    {
      nAnim = 0;
    }

    if (localAnimationIndex < nAnim)
    {
      return importerInfo.Importer->IsAnimationEnabled(localAnimationIndex);
    }
    else
    {
      localAnimationIndex -= nAnim;
    }
  }
  return false;
}

//----------------------------------------------------------------------------
vtkIdType vtkF3DMetaImporter::GetNumberOfCameras()
{
  return std::accumulate(this->Pimpl->Importers.begin(), this->Pimpl->Importers.end(), 0,
    [](vtkIdType a, const auto& importerInfo)
    { return a + importerInfo.Importer->GetNumberOfCameras(); });
}

//----------------------------------------------------------------------------
std::string vtkF3DMetaImporter::GetCameraName(vtkIdType camIndex)
{
  vtkIdType localCameraIndex = camIndex;
  for (const auto& importerInfo : this->Pimpl->Importers)
  {
    const vtkIdType nCam = importerInfo.Importer->GetNumberOfCameras();
    if (localCameraIndex < nCam)
    {
      std::string name = importerInfo.Importer->GetCameraName(localCameraIndex);
      if (name.empty())
      {
        name = "unnamed_" + std::to_string(camIndex);
      }
      return name;
    }
    else
    {
      localCameraIndex -= nCam;
    }
  }
  return "";
}

//----------------------------------------------------------------------------
void vtkF3DMetaImporter::SetCameraIndex(std::optional<vtkIdType> camIndex)
{
  this->Pimpl->CameraIndex = camIndex;
}

//----------------------------------------------------------------------------
void vtkF3DMetaImporter::SetVirtualCameraOrbitPeriod(double period)
{
  this->Pimpl->VirtualCameraOrbitPeriod = period;
  this->Pimpl->VirtualCameraAngle = 0.0;
  this->Pimpl->VirtualCameraNeedsUpdate = false;
}

//----------------------------------------------------------------------------
double vtkF3DMetaImporter::GetVirtualCameraAngle()
{
  return this->Pimpl->VirtualCameraAngle;
}

//----------------------------------------------------------------------------
void vtkF3DMetaImporter::SetVirtualCameraNeedsUpdate(bool needsUpdate)
{
  this->Pimpl->VirtualCameraNeedsUpdate = needsUpdate;
}

//----------------------------------------------------------------------------
bool vtkF3DMetaImporter::GetVirtualCameraNeedsUpdate()
{
  return this->Pimpl->VirtualCameraNeedsUpdate;
}

//----------------------------------------------------------------------------
bool vtkF3DMetaImporter::GetTemporalInformation(
  vtkIdType animationIndex, double timeRange[2], int& nbTimeSteps, vtkDoubleArray* timeSteps)
{
  if (this->Pimpl->IsVirtualAnimation(animationIndex))
  {
    // The virtual animation lasts one turn of the camera: its time goes from 0 to |period|,
    // with 5 key frames, one every quarter turn
    timeRange[0] = 0.0;
    timeRange[1] = std::abs(this->Pimpl->VirtualCameraOrbitPeriod);

    nbTimeSteps = 5;
    timeSteps->SetNumberOfTuples(nbTimeSteps);
    for (int i = 0; i < nbTimeSteps; i++)
    {
      timeSteps->SetValue(i, timeRange[1] * i / (nbTimeSteps - 1));
    }
    return true;
  }

  vtkIdType localAnimationIndex = animationIndex - this->Pimpl->VirtualAnimationCount();
  for (const auto& importerInfo : this->Pimpl->Importers)
  {
    vtkIdType nAnim = importerInfo.Importer->GetNumberOfAnimations();
    if (nAnim < 0)
    {
      nAnim = 0;
    }

    if (localAnimationIndex < nAnim)
    {
#if VTK_VERSION_NUMBER < VTK_VERSION_CHECK(9, 5, 20251210)
      vtkF3DImporter* f3dImporter = vtkF3DImporter::SafeDownCast(importerInfo.Importer);
      if (f3dImporter)
      {
        return f3dImporter->GetTemporalInformation(
          localAnimationIndex, timeRange, nbTimeSteps, timeSteps);
      }
      else
      {
        return importerInfo.Importer->GetTemporalInformation(
          localAnimationIndex, 0, nbTimeSteps, timeRange, timeSteps);
      }
#else
      return importerInfo.Importer->GetTemporalInformation(
        localAnimationIndex, timeRange, nbTimeSteps, timeSteps);
#endif
    }
    else
    {
      localAnimationIndex -= nAnim;
    }
  }
  return false;
}

//----------------------------------------------------------------------------
bool vtkF3DMetaImporter::UpdateAtTimeValue(double timeValue)
{
  bool ret = true;
  for (const auto& importerInfo : this->Pimpl->Importers)
  {
    ret = ret && importerInfo.Importer->UpdateAtTimeValue(timeValue);
  }

  if (this->Pimpl->HasVirtualCamera() && this->Pimpl->VirtualAnimationEnabled)
  {
    this->Pimpl->VirtualCameraAngle = 360.0 * timeValue / this->Pimpl->VirtualCameraOrbitPeriod;
    this->Pimpl->VirtualCameraNeedsUpdate = true;
  }

  // Update coloring and point sprites
  for (auto& cs : this->Pimpl->ColoringActorsAndMappers)
  {
    cs.Mapper->SetInputData(
      vtkPolyDataMapper::SafeDownCast(cs.OriginalActor->GetMapper())->GetInput());

    const bool visi = cs.Actor->GetVisibility();
    cs.Actor->vtkProp3D::ShallowCopy(cs.OriginalActor);
    cs.Actor->SetVisibility(visi);
  }
  for (auto& pss : this->Pimpl->PointSpritesActorsAndMappers)
  {
    if (!vtkF3DGenericImporter::SafeDownCast(pss.Importer))
    {
      pss.Mapper->SetInputData(
        vtkPolyDataMapper::SafeDownCast(pss.OriginalActor->GetMapper())->GetInput());
      const bool visi = pss.Actor->GetVisibility();
      pss.Actor->vtkProp3D::ShallowCopy(pss.OriginalActor);
      pss.Actor->SetVisibility(visi);
    }
  }

  this->Pimpl->UpdateTime.Modified();
  return ret;
}

//----------------------------------------------------------------------------
void vtkF3DMetaImporter::UpdateInfoForColoring()
{
  if (this->Pimpl->UpdateTime.GetMTime() > this->Pimpl->ColoringInfoTime.GetMTime())
  {
    for (const auto& importerInfo : this->Pimpl->Importers)
    {
      vtkActorCollection* actorCollection = importerInfo.Importer->GetImportedActors();

      // Recover generic importer if any (for indexed access to points/image)
      vtkF3DGenericImporter* genericImporter =
        vtkF3DGenericImporter::SafeDownCast(importerInfo.Importer);
      vtkIdType actorIndex = 0;

      vtkCollectionSimpleIterator ait;
      actorCollection->InitTraversal(ait);
      while (auto* actor = actorCollection->GetNextActor(ait))
      {
        vtkPolyDataMapper* pdMapper = vtkPolyDataMapper::SafeDownCast(actor->GetMapper());
        // Check for actor's poly data mapper, skip if none exists
        if (pdMapper == nullptr)
        {
          F3DLog::Print(
            F3DLog::Severity::Warning, "Actor has no mapped poly data and will not be colored.");
          continue;
        }

        // Update coloring vectors, with a dedicated logic for generic importer
        vtkDataSet* datasetForColoring = pdMapper->GetInput();
        if (genericImporter)
        {
          // Use indexed accessor for composite support
          if (genericImporter->GetImportedImage(actorIndex))
          {
            datasetForColoring = genericImporter->GetImportedImage(actorIndex);
          }
          else if (genericImporter->GetImportedPoints(actorIndex))
          {
            datasetForColoring = genericImporter->GetImportedPoints(actorIndex);
          }
        }
        this->Pimpl->ColoringInfoHandler.UpdateColoringInfo(datasetForColoring);

        actorIndex++;
      }
    }
    this->Pimpl->ColoringInfoTime.Modified();
  }
}

//----------------------------------------------------------------------------
vtkF3DMetaImporter::SceneInfo vtkF3DMetaImporter::GetSceneInfo() const
{
  vtkF3DMetaImporter::SceneInfo info;
  info.NumberOfImporters = static_cast<int>(this->Pimpl->Importers.size());
  info.NumberOfActors = this->ActorCollection->GetNumberOfItems();

  vtkCollectionSimpleIterator ait;
  this->ActorCollection->InitTraversal(ait);
  while (auto* actor = this->ActorCollection->GetNextActor(ait))
  {
    vtkPolyData* surface = vtkPolyDataMapper::SafeDownCast(actor->GetMapper())->GetInput();
    info.NumberOfPoints += surface->GetNumberOfPoints();
    info.NumberOfCells += surface->GetNumberOfCells();
  }

  return info;
}

//----------------------------------------------------------------------------
std::string vtkF3DMetaImporter::GetMetaDataDescription() const
{
  const vtkF3DMetaImporter::SceneInfo info = this->GetSceneInfo();

  std::string description;
  if (info.NumberOfImporters > 1)
  {
    description += "Number of files: ";
    description += std::to_string(info.NumberOfImporters);
    description += "\n";
  }

  description += "Number of actors: ";
  description += std::to_string(info.NumberOfActors);
  description += "\n";
  description += "Number of points: ";
  description += std::to_string(info.NumberOfPoints);
  description += "\n";
  description += "Number of cells: ";
  description += std::to_string(info.NumberOfCells);
  return description;
}

//----------------------------------------------------------------------------
F3DColoringInfoHandler& vtkF3DMetaImporter::GetColoringInfoHandler()
{
  this->UpdateInfoForColoring();
  return this->Pimpl->ColoringInfoHandler;
}

//----------------------------------------------------------------------------
vtkMTimeType vtkF3DMetaImporter::GetUpdateMTime()
{
  return this->Pimpl->UpdateTime.GetMTime();
}
