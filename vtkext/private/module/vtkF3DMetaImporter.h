/**
 * @class   vtkF3DMetaImporter
 * @brief
 */

#ifndef vtkF3DMetaImporter_h
#define vtkF3DMetaImporter_h

#include "F3DColoringInfoHandler.h"
#include "vtkF3DImporter.h"

#include <vtkActor.h>
#include <vtkBoundingBox.h>
#include <vtkGlyph3DMapper.h>
#include <vtkPointGaussianMapper.h>
#include <vtkProperty.h>
#include <vtkSmartVolumeMapper.h>
#include <vtkVolume.h>

#include <memory>
#include <string>
#include <vector>

class vtkF3DMetaImporter : public vtkF3DImporter
{
public:
  static vtkF3DMetaImporter* New();
  vtkTypeMacro(vtkF3DMetaImporter, vtkF3DImporter);

  ///@{
  /**
   * Structs used to transfer actors information to the F3D renderer
   */
  struct VolumeStruct
  {
    explicit VolumeStruct(vtkActor* originalActor)
      : OriginalActor(originalActor)
    {
      this->Mapper->SetRequestedRenderModeToGPU();
      this->Prop->SetMapper(this->Mapper);
    }
    vtkNew<vtkVolume> Prop;
    vtkNew<vtkSmartVolumeMapper> Mapper;
    vtkActor* OriginalActor;
  };

  struct PointSpritesStruct
  {
    explicit PointSpritesStruct(vtkActor* originalActor, vtkImporter* importer)
      : OriginalActor(originalActor)
      , Importer(importer)
    {
      this->Actor->vtkProp3D::ShallowCopy(originalActor);
      this->Actor->SetMapper(this->Mapper);
    }

    vtkNew<vtkActor> Actor;
    vtkNew<vtkPointGaussianMapper> Mapper;
    vtkActor* OriginalActor;
    vtkImporter* Importer;
  };

  struct NormalGlyphsStruct
  {
    explicit NormalGlyphsStruct(vtkActor* originalActor, vtkImporter* importer)
      : OriginalActor(originalActor)
      , Importer(importer)
    {
      this->Actor->vtkProp3D::ShallowCopy(originalActor);
      this->Actor->SetMapper(this->GlyphMapper);
    }

    vtkNew<vtkActor> Actor;
    vtkActor* OriginalActor;
    vtkImporter* Importer;
    vtkNew<vtkGlyph3DMapper> GlyphMapper;
    bool InputDataHasNormals = false;
  };

  struct ColoringStruct
  {
    explicit ColoringStruct(vtkActor* originalActor)
      : OriginalActor(originalActor)
    {
      this->Actor->GetProperty()->SetPointSize(10.0);
      this->Actor->GetProperty()->SetLineWidth(1.0);
      this->Actor->GetProperty()->SetRoughness(0.3);
      this->Actor->GetProperty()->SetBaseIOR(1.5);
      this->Actor->GetProperty()->SetInterpolationToPBR();
      this->Actor->vtkProp3D::ShallowCopy(originalActor);
      this->Actor->SetMapper(this->Mapper);
      this->Mapper->InterpolateScalarsBeforeMappingOn();
    }
    vtkNew<vtkActor> Actor;
    vtkNew<vtkPolyDataMapper> Mapper;
    vtkActor* OriginalActor;
  };

  struct ImporterInfo
  {
    std::string Name;
    vtkSmartPointer<vtkImporter> Importer;
    bool Updated = false;
    vtkSmartPointer<vtkDataAssembly> DataAssembly;
  };
  ///@}

  /**
   * Clear all importers and internal structures
   */
  void Clear();

  /**
   * Add an importer to update when importing all actors
   * The first element is a descriptor and the second element is the internal importer to add
   */
  void AddImporter(const std::pair<std::string, vtkSmartPointer<vtkImporter>>& importer);

  /**
   * Get the bounding box of all geometry actors
   * Should be called after actors have been imported
   */
  const vtkBoundingBox& GetGeometryBoundingBox();

  struct SceneInfo
  {
    int NumberOfImporters = 0;
    int NumberOfActors = 0;
    vtkIdType NumberOfPoints = 0;
    vtkIdType NumberOfCells = 0;
  };

  /**
   * Recover counters describing all imported data.
   * Only surface actors are taken into account for point and cell count
   */
  SceneInfo GetSceneInfo() const;

  /**
   * Get a meta data description of all imported data, built from GetSceneInfo
   */
  std::string GetMetaDataDescription() const;

  F3DColoringInfoHandler& GetColoringInfoHandler();

  ///@{
  /**
   * API to recover information about all imported actors, point sprites and volume if any
   */
  const std::vector<ColoringStruct>& GetColoringActorsAndMappers();
  const std::vector<NormalGlyphsStruct>& GetNormalGlyphsActorsAndMappers();
  const std::vector<PointSpritesStruct>& GetPointSpritesActorsAndMappers();
  const std::vector<VolumeStruct>& GetVolumePropsAndMappers();
  ///@}

  /**
   * XXX: HIDE the vtkImporter::Update method and declare our own
   * Import each of of the add importers into the first renderer of the render window.
   * Importers that have already been imported will be skipped
   * Also handles camera index if specified
   * After import, create point sprites actors for all importers, and volume props
   * for generic importer if compatible.
   */
  bool Update();

  /**
   * Concatenate individual importers output description into one and return it
   */
  std::string GetOutputsDescription() override;

  /**
   * Information key used to propagate the array name used as texture coordinates
   */
  static vtkInformationIntegerKey* ACTOR_HIDDEN();

  /**
   * Get the number of importers
   */
  int GetImporterInfoCount();

  /**
   * Return info about a specific importer
   */
  const ImporterInfo& GetImporterInfo(int index);

  struct NodeInfo
  {
    int Id = -1;
    int ParentId = -1;
    int Level = 0;
    std::string Label;
    bool Visible = true;
    bool HasChildren = false;
    bool Collapsed = false;
  };

  /**
   * Recover the scene hierarchy of all importers as a flat vector, in depth-first pre-order,
   * so that a parent node always precedes its children.
   */
  std::vector<NodeInfo> GetSceneHierarchyNodes() const;

  /**
   * Set the visibility of the node identified by nodeId and of all the nodes in its subtree.
   * Return false if nodeId does not identify any node, true otherwise.
   */
  bool SetNodeVisibility(int nodeId, bool visible);

  /**
   * Same as SetNodeVisibility but identifying the node with an importer index and a node id in the
   * data assembly of that importer, as used by the scene hierarchy widget.
   */
  void SetAssemblyNodeVisibility(int importerIndex, int assemblyNodeId, bool visible);

  /**
   * Recover the label to display for the provided node of the provided data assembly.
   * Return a placeholder when the node does not provide any label.
   */
  static const char* GetNodeLabel(const vtkDataAssembly* assembly, int assemblyNodeId);

  ///@{
  /**
   * Implement vtkImporter animation API with the virtual camera animation first, if any, then the
   * animations of each individual importers one after the other No input checking on animationIndex
   */
  AnimationSupportLevel GetAnimationSupportLevel() override;
  vtkIdType GetNumberOfAnimations() override;
  std::string GetAnimationName(vtkIdType animationIndex) override;
  void EnableAnimation(vtkIdType animationIndex) override;
  void DisableAnimation(vtkIdType animationIndex) override;
  bool IsAnimationEnabled(vtkIdType animationIndex) override;
  bool GetTemporalInformation(vtkIdType animationIndex, double timeRange[2], int& nbTimeSteps,
    vtkDoubleArray* timeSteps) override;
  ///@}

  ///@{
  /**
   * Implement vtkImporter camera API by adding cameras for each individual importers one after the
   * other No input checking on camIndex. Please note `void SetCamera(vtkIdType camIndex);` is not
   * reimplemented nor used.
   */
  vtkIdType GetNumberOfCameras() override;
  std::string GetCameraName(vtkIdType camIndex) override;
  void SetCameraIndex(std::optional<vtkIdType> camIndex);
  ///@}

  /**
   * Set the time in seconds the virtual camera takes for one turn around its focal point, about
   * the up direction of the renderer.
   * Positive turns it counter-clockwise seen from above, negative clockwise.
   * Zero, the default, disables the virtual camera, otherwise it is the first animation.
   * While that animation is enabled, each time update sets the angle of the virtual camera.
   * Setting the period restarts the orbit at time zero.
   */
  void SetVirtualCameraOrbitPeriod(double period);

  /**
   * Get the angle in degrees of the virtual camera on its orbit, zero at time zero.
   */
  double GetVirtualCameraAngle();

  ///@{
  /**
   * Set/Get if the angle of the virtual camera changed and is still to be applied to the camera.
   * A time update of the virtual camera animation sets it, setting the period clears it.
   */
  void SetVirtualCameraNeedsUpdate(bool needsUpdate);
  bool GetVirtualCameraNeedsUpdate();
  ///@}

  /**
   * Update each individual importer at the provided value
   */
  bool UpdateAtTimeValue(double timeValue) override;

  /**
   * Get the update mTime
   */
  vtkMTimeType GetUpdateMTime();

protected:
  vtkF3DMetaImporter();
  ~vtkF3DMetaImporter() override;

private:
  vtkF3DMetaImporter(const vtkF3DMetaImporter&) = delete;
  void operator=(const vtkF3DMetaImporter&) = delete;

  /**
   * Hide vtkImporter::SetCamera to ensure it is not being used
   */
  using vtkImporter::SetCamera;

  /**
   * Recover coloring information from each individual importer
   * and store result in internal fields
   */
  void UpdateInfoForColoring();

  struct Internals;
  std::unique_ptr<Internals> Pimpl;
};

#endif
