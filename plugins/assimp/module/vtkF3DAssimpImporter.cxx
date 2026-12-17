#include "vtkF3DAssimpImporter.h"

#include <vtkActor.h>
#include <vtkActorCollection.h>
#include <vtkCamera.h>
#include <vtkDoubleArray.h>
#include <vtkFloatArray.h>
#include <vtkImageData.h>
#include <vtkImageReader2.h>
#include <vtkImageReader2Factory.h>
#include <vtkInformation.h>
#include <vtkLight.h>
#include <vtkMatrix4x4.h>
#include <vtkObjectFactory.h>
#include <vtkPointData.h>
#include <vtkPoints.h>
#include <vtkPolyData.h>
#include <vtkPolyDataMapper.h>
#include <vtkPolyDataTangents.h>
#include <vtkProperty.h>
#include <vtkQuaternion.h>
#include <vtkRenderer.h>
#include <vtkResourceParser.h>
#include <vtkShaderProperty.h>
#include <vtkSmartPointer.h>
#include <vtkStringArray.h>
#include <vtkTexture.h>
#include <vtkTransform.h>
#include <vtkTriangleFilter.h>
#include <vtkUniforms.h>
#include <vtkUnsignedShortArray.h>
#include <vtkVersion.h>
#include <vtksys/SystemTools.hxx>

#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 5, 20251016)
#include <vtkMemoryResourceStream.h>
#endif

#include <assimp/Exceptional.h>
#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include <algorithm>
#include <cctype>
#include <memory>
#include <regex>
#include <set>
#include <span>
#include <string>
#include <unordered_map>

vtkStandardNewMacro(vtkF3DAssimpImporter);

class vtkF3DAssimpImporter::vtkInternals
{
public:
  //----------------------------------------------------------------------------
  explicit vtkInternals(vtkF3DAssimpImporter* parent)
    : Parent(parent)
  {
  }

  //----------------------------------------------------------------------------
  /**
   * Import cameras
   */
  void ImportCameras(vtkRenderer* renderer)
  {
    if (this->Scene)
    {
      for (unsigned int i = 0; i < this->Scene->mNumCameras; i++)
      {
        aiCamera* aCam = this->Scene->mCameras[i];
        vtkNew<vtkCamera> vCam;
        vCam->SetPosition(aCam->mPosition[0], aCam->mPosition[1], aCam->mPosition[2]);
        vCam->SetViewUp(aCam->mUp[0], aCam->mUp[1], aCam->mUp[2]);
        vCam->SetFocalPoint(aCam->mPosition[0] + aCam->mLookAt[0],
          aCam->mPosition[1] + aCam->mLookAt[1], aCam->mPosition[2] + aCam->mLookAt[2]);

        // Store the non transformed camera alongside another camera that will be initialized later
        const vtkNew<vtkCamera> transformedCam;
        this->Cameras.push_back({ aCam->mName.data, { vCam, transformedCam } });
      }

      // update transformed camera using global matrix nodes and non transformed cameras
      this->UpdateCameras();

      if (this->ActiveCameraIndex >= 0 &&
        this->ActiveCameraIndex < static_cast<vtkIdType>(this->Cameras.size()))
      {
        renderer->SetActiveCamera(this->Cameras[this->ActiveCameraIndex].second.second);
      }
    }
  }

  //----------------------------------------------------------------------------
  /**
   * Import lights
   */
  void ImportLights(vtkRenderer* renderer)
  {
    if (this->Scene)
    {
      const int nbLights = this->Scene->mNumLights;

      if (nbLights > 0)
      {
        for (int i = 0; i < nbLights; i++)
        {
          aiLight* aLight = this->Scene->mLights[i];

          vtkNew<vtkLight> light;
          light->SetPosition(aLight->mPosition[0], aLight->mPosition[1], aLight->mPosition[2]);
          light->SetFocalPoint(aLight->mPosition[0] + aLight->mDirection[0],
            aLight->mPosition[1] + aLight->mDirection[1],
            aLight->mPosition[2] + aLight->mDirection[2]);

          // XXX There is nothing preventing assimp to provide very high values
          // but most models with lights seems to be normalized with 1.
          light->SetAmbientColor(
            aLight->mColorAmbient[0], aLight->mColorAmbient[1], aLight->mColorAmbient[2]);
          light->SetDiffuseColor(
            aLight->mColorDiffuse[0], aLight->mColorDiffuse[1], aLight->mColorDiffuse[2]);
          light->SetSpecularColor(
            aLight->mColorSpecular[0], aLight->mColorSpecular[1], aLight->mColorSpecular[2]);
          light->SetLightTypeToSceneLight();

          switch (aLight->mType)
          {
            case aiLightSourceType::aiLightSource_DIRECTIONAL:
              light->PositionalOff();
              break;
            case aiLightSourceType::aiLightSource_POINT:
              light->SetConeAngle(90);
              light->PositionalOn();
              // Needed because of https://github.com/assimp/assimp/issues/4948
              light->SetAttenuationValues(/*aLight->mAttenuationConstant*/ 1.0,
                aLight->mAttenuationLinear, aLight->mAttenuationQuadratic);
              break;
            case aiLightSourceType::aiLightSource_SPOT:
              if (this->Parent->GetMemoryHint() == "dae")
              {
                // Needed because of https://github.com/assimp/assimp/issues/4949
                light->SetConeAngle(vtkMath::DegreesFromRadians(aLight->mAngleInnerCone) / 2);
              }
              else
              {
                light->SetConeAngle(vtkMath::DegreesFromRadians(aLight->mAngleOuterCone) / 2);
              }
              light->PositionalOn();
              // Needed because of https://github.com/assimp/assimp/issues/4948
              light->SetAttenuationValues(/*aLight->mAttenuationConstant*/ 1.0,
                aLight->mAttenuationLinear, aLight->mAttenuationQuadratic);
              break;
            case aiLightSourceType::aiLightSource_AREA:
            case aiLightSourceType::aiLightSource_AMBIENT:
            default:
              vtkWarningWithObjectMacro(
                this->Parent, "Unsupported light type: " << aLight->mName.data);
              continue;
              break;
          }

          renderer->AddLight(light);
          this->Lights.emplace_back(aLight->mName.data, light);
        }
      }

      // update light global matrix nodes
      this->UpdateLights();
    }
  }

  //----------------------------------------------------------------------------
  /**
   * Generate a VTK texture from a file path
   */
  vtkSmartPointer<vtkTexture> CreateTexture(const char* path, bool sRGB = false)
  {
    vtkSmartPointer<vtkTexture> vTexture;

    if (path[0] == '*')
    {
      const int texIndex = std::atoi(path + 1);

      if (texIndex >= 0 && texIndex < static_cast<int>(this->EmbeddedTextures.size()))
      {
        vTexture = this->EmbeddedTextures[texIndex];
      }
    }

    if (!vTexture)
    {
      // sometimes, embedded textures are indexed by filename
      const aiTexture* aTexture = this->Scene->GetEmbeddedTexture(path);

      if (aTexture)
      {
        vTexture = this->CreateEmbeddedTexture(aTexture);
      }
      else
      {
        const char* filename = this->Parent->GetFileName();
        if (!filename)
        {
          vtkWarningWithObjectMacro(
            this->Parent, "Cannot read texture from file without a filename");
          return nullptr;
        }

        const std::string dir = vtksys::SystemTools::GetParentDirectory(filename);
        std::string texturePath = vtksys::SystemTools::CollapseFullPath(path, dir);

        // try to get the texture in the same dir as the model file
        if (!vtksys::SystemTools::FileExists(texturePath))
        {
          const std::string fileName = vtksys::SystemTools::GetFilenameName(path);
          texturePath = vtksys::SystemTools::CollapseFullPath(fileName, dir);
        }

        if (vtksys::SystemTools::FileExists(texturePath))
        {
          vtkSmartPointer<vtkImageReader2> reader;
          reader.TakeReference(vtkImageReader2Factory::CreateImageReader2(texturePath.c_str()));

          if (!reader)
          {
            vtkWarningWithObjectMacro(
              this->Parent, "Cannot instantiate the image reader for texture: " << texturePath);
            return nullptr;
          }

          reader->SetFileName(texturePath.c_str());

          vTexture = vtkSmartPointer<vtkTexture>::New();
          vTexture->SetInputConnection(reader->GetOutputPort());
        }
        else
        {
          vtkWarningWithObjectMacro(this->Parent, "Cannot find texture: " << texturePath);
          return nullptr;
        }
      }
    }

    vTexture->MipmapOn();
    vTexture->InterpolateOn();
    vTexture->SetColorModeToDirectScalars();
    vTexture->SetUseSRGBColorSpace(sRGB);

    return vTexture;
  }

  //----------------------------------------------------------------------------
  /**
   * Generate a VTK texture from an embedded ASSIMP texture
   */
  vtkSmartPointer<vtkTexture> CreateEmbeddedTexture(const aiTexture* aTexture)
  {
    vtkNew<vtkTexture> vTexture;

    if (aTexture->mHeight == 0)
    {
      const std::string fileType = aTexture->achFormatHint;

      vtkSmartPointer<vtkImageReader2> reader;
      reader.TakeReference(
        vtkImageReader2Factory::CreateImageReader2FromExtension(fileType.c_str()));

      if (reader)
      {
#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 5, 20251016)
        vtkNew<vtkMemoryResourceStream> stream;
        stream->SetBuffer(aTexture->pcData, aTexture->mWidth);
        reader->SetStream(stream);
#else
        reader->SetMemoryBuffer(aTexture->pcData);
        reader->SetMemoryBufferLength(aTexture->mWidth);
#endif
        reader->Update();
        vTexture->SetInputConnection(reader->GetOutputPort());
      }
    }
    else
    {
      // Sometimes Assimp returns corrupted textures (encountered with 3MF)
      // Let's validate it before trying to read it
      // See https://github.com/assimp/assimp/issues/5328
      const std::regex validRegexp("[rgba]{4}[0-9]{4}");

      if (std::regex_match(aTexture->achFormatHint, validRegexp))
      {
        // only "rgba8888" is supported for now
        vtkNew<vtkImageData> img;
        img->SetDimensions(aTexture->mWidth, aTexture->mHeight, 1);
        img->AllocateScalars(VTK_UNSIGNED_CHAR, 4);

        unsigned char* imageBuffer = reinterpret_cast<unsigned char*>(img->GetScalarPointer());
        std::copy(imageBuffer, imageBuffer + 4 * aTexture->mWidth * aTexture->mHeight,
          reinterpret_cast<unsigned char*>(aTexture->pcData));

        vTexture->SetInputData(img);
      }
    }

    return vTexture;
  }

  //----------------------------------------------------------------------------
  /**
   * Generate a VTK property from ASSIMP material
   */
  vtkSmartPointer<vtkProperty> CreateMaterial(const aiMaterial* material)
  {
    vtkNew<vtkProperty> property;

    int shadingModel;
    if (material->Get(AI_MATKEY_SHADING_MODEL, shadingModel) == aiReturn_SUCCESS)
    {
      switch (shadingModel)
      {
        case aiShadingMode_Flat:
          property->SetInterpolationToFlat();
          break;
        case aiShadingMode_Gouraud:
        case aiShadingMode_Phong:
        case aiShadingMode_Blinn:
        case aiShadingMode_Minnaert:
          property->SetInterpolationToPhong();
          break;
        case aiShadingMode_OrenNayar:
        case aiShadingMode_CookTorrance:
        case aiShadingMode_Fresnel:
          property->SetInterpolationToPBR();
          break;
        case aiShadingMode_Toon:
        case aiShadingMode_NoShading:
          property->LightingOff();
      }
    }

    ai_real opacity;
    if (material->Get(AI_MATKEY_OPACITY, opacity) == aiReturn_SUCCESS)
    {
      property->SetOpacity(opacity);
    }

    auto toSRGB = [](float c) { return std::pow(c, 1.0 / 2.2); };

    aiColor4D diffuse;
    if (material->Get(AI_MATKEY_COLOR_DIFFUSE, diffuse) == aiReturn_SUCCESS)
    {
      property->SetColor(toSRGB(diffuse.r), toSRGB(diffuse.g), toSRGB(diffuse.b));
    }

    aiColor4D specular;
    if (material->Get(AI_MATKEY_COLOR_SPECULAR, specular) == aiReturn_SUCCESS)
    {
      property->SetSpecularColor(toSRGB(specular.r), toSRGB(specular.g), toSRGB(specular.b));
    }

    aiColor4D ambient;
    if (material->Get(AI_MATKEY_COLOR_AMBIENT, ambient) == aiReturn_SUCCESS)
    {
      property->SetAmbientColor(toSRGB(ambient.r), toSRGB(ambient.g), toSRGB(ambient.b));
    }

    aiString texDiffuse;
    if (material->GetTexture(aiTextureType_DIFFUSE, 0, &texDiffuse) == aiReturn_SUCCESS)
    {
      const vtkSmartPointer<vtkTexture> tex = this->CreateTexture(texDiffuse.C_Str());
      if (tex)
      {
        property->SetTexture("diffuseTex", tex);
      }
    }

    aiString texNormal;
    if (material->GetTexture(aiTextureType_NORMALS, 0, &texNormal) == aiReturn_SUCCESS)
    {
      const vtkSmartPointer<vtkTexture> tex = this->CreateTexture(texNormal.C_Str());
      if (tex)
      {
        property->SetTexture("normalTex", tex);
      }
    }

    aiString texAlbedo;
    if (material->GetTexture(aiTextureType_BASE_COLOR, 0, &texAlbedo) == aiReturn_SUCCESS)
    {
      const vtkSmartPointer<vtkTexture> tex = this->CreateTexture(texAlbedo.C_Str(), true);
      if (tex)
      {
        property->SetTexture("albedoTex", tex);
      }
    }

    aiString texEmissive;
    if (material->GetTexture(aiTextureType_EMISSIVE, 0, &texEmissive) == aiReturn_SUCCESS)
    {
      const vtkSmartPointer<vtkTexture> tex = this->CreateTexture(texEmissive.C_Str(), true);
      if (tex)
      {
        property->SetTexture("emissiveTex", tex);
      }
    }

    return property;
  }

  //----------------------------------------------------------------------------
  /**
   * Generate a VTK polyData from ASSIMP mesh
   */
  vtkSmartPointer<vtkPolyData> CreateMesh(const aiMesh* mesh)
  {
    vtkNew<vtkPolyData> polyData;

    vtkNew<vtkPoints> points;
    points->SetNumberOfPoints(mesh->mNumVertices);
    for (unsigned int i = 0; i < mesh->mNumVertices; i++)
    {
      const aiVector3D& p = mesh->mVertices[i];
      points->SetPoint(i, p.x, p.y, p.z);
    }
    polyData->SetPoints(points);

    if (mesh->HasNormals())
    {
      vtkNew<vtkFloatArray> normals;
      normals->SetNumberOfComponents(3);
      normals->SetName("Normal");
      normals->SetNumberOfTuples(mesh->mNumVertices);
      for (unsigned int i = 0; i < mesh->mNumVertices; i++)
      {
        const aiVector3D& n = mesh->mNormals[i];
        float tuple[3] = { n.x, n.y, n.z };
        normals->SetTypedTuple(i, tuple);
      }
      polyData->GetPointData()->SetNormals(normals);
    }

    // currently, VTK only supports 1 texture coordinates
    const unsigned int textureIndex = 0;
    if (mesh->HasTextureCoords(textureIndex) && mesh->mNumUVComponents[textureIndex] == 2)
    {
      vtkNew<vtkFloatArray> tcoords;
      tcoords->SetNumberOfComponents(2);
      tcoords->SetName("UV");
      tcoords->SetNumberOfTuples(mesh->mNumVertices);
      for (unsigned int i = 0; i < mesh->mNumVertices; i++)
      {
        const aiVector3D& t = mesh->mTextureCoords[textureIndex][i];
        float tuple[2] = { t.x, t.y };
        tcoords->SetTypedTuple(i, tuple);
      }
      polyData->GetPointData()->SetTCoords(tcoords);
    }

    if (mesh->HasTangentsAndBitangents())
    {
      vtkNew<vtkFloatArray> tangents;
      tangents->SetNumberOfComponents(3);
      tangents->SetName("Tangents");
      tangents->SetNumberOfTuples(mesh->mNumVertices);
      for (unsigned int i = 0; i < mesh->mNumVertices; i++)
      {
        const aiVector3D& t = mesh->mTangents[i];
        float tuple[3] = { t.x, t.y, t.z };
        tangents->SetTypedTuple(i, tuple);
      }
      polyData->GetPointData()->SetTangents(tangents);
    }

    if (mesh->HasVertexColors(0))
    {
      vtkNew<vtkFloatArray> colors;
      colors->SetNumberOfComponents(4);
      colors->SetName("Colors");
      colors->SetNumberOfTuples(mesh->mNumVertices);
      for (unsigned int i = 0; i < mesh->mNumVertices; i++)
      {
        const aiColor4D& c = mesh->mColors[0][i];
        float tuple[4] = { c.r, c.g, c.b, c.a };
        colors->SetTypedTuple(i, tuple);
      }
      polyData->GetPointData()->SetScalars(colors);
    }

    vtkNew<vtkCellArray> verticesCells;
    vtkNew<vtkCellArray> linesCells;
    vtkNew<vtkCellArray> polysCells;

    for (unsigned int i = 0; i < mesh->mNumFaces; i++)
    {
      const aiFace& face = mesh->mFaces[i];

      if (face.mNumIndices == 1)
      {
        const vtkIdType vId = static_cast<vtkIdType>(face.mIndices[0]);
        verticesCells->InsertNextCell(1, &vId);
      }
      else if (face.mNumIndices == 2)
      {
        vtkIdType fId[2] = { static_cast<vtkIdType>(face.mIndices[0]),
          static_cast<vtkIdType>(face.mIndices[1]) };
        linesCells->InsertNextCell(2, fId);
      }
      else
      {
        vtkIdType fId[AI_MAX_FACE_INDICES];
        for (unsigned int j = 0; j < face.mNumIndices; j++)
        {
          fId[j] = static_cast<vtkIdType>(face.mIndices[j]);
        }
        polysCells->InsertNextCell(face.mNumIndices, fId);
      }
    }

    polyData->SetVerts(verticesCells);
    polyData->SetLines(linesCells);
    polyData->SetPolys(polysCells);

    if (mesh->mNumBones > 0)
    {
      struct SkinData
      {
        unsigned short boneId[4] = { 0, 0, 0, 0 };
        float weight[4] = { 0, 0, 0, 0 };
        unsigned int nb = 0;
      };

      std::vector<SkinData> skinPoints(mesh->mNumVertices);

      vtkNew<vtkStringArray> bonesList;
      bonesList->SetName("Bones");

      vtkNew<vtkDoubleArray> bonesTransform;
      bonesTransform->SetName("InverseBindMatrices");
      bonesTransform->SetNumberOfComponents(16);

      for (unsigned int i = 0; i < mesh->mNumBones; i++)
      {
        aiBone* bone = mesh->mBones[i];

        bonesList->InsertValue(i, bone->mName.data);

        for (unsigned int j = 0; j < bone->mNumWeights; j++)
        {
          const aiVertexWeight& vw = bone->mWeights[j];

          SkinData& data = skinPoints[vw.mVertexId];

          // F3D mapper supports only 4 weights per vertex
          if (data.nb >= 4)
          {
            continue;
          }
          data.boneId[data.nb] = i;
          data.weight[data.nb] = vw.mWeight;
          data.nb++;
        }

        vtkNew<vtkMatrix4x4> ibm;
        ConvertMatrix(bone->mOffsetMatrix, ibm);

        bonesTransform->InsertNextTypedTuple(ibm->GetData());
      }

      vtkNew<vtkFloatArray> weights;
      weights->SetName("WEIGHTS_0");
      weights->SetNumberOfComponents(4);
      weights->SetNumberOfTuples(mesh->mNumVertices);

      vtkNew<vtkUnsignedShortArray> boneIds;
      boneIds->SetName("JOINTS_0");
      boneIds->SetNumberOfComponents(4);
      boneIds->SetNumberOfTuples(mesh->mNumVertices);

      for (unsigned int i = 0; i < mesh->mNumVertices; i++)
      {
        for (int j = 0; j < 4; j++)
        {
          weights->SetTypedComponent(i, j, skinPoints[i].weight[j]);
          boneIds->SetTypedComponent(i, j, skinPoints[i].boneId[j]);
        }
      }

      polyData->GetPointData()->AddArray(weights);
      polyData->GetPointData()->AddArray(boneIds);

      polyData->GetFieldData()->AddArray(bonesList);
      polyData->GetFieldData()->AddArray(bonesTransform);
    }

    if (mesh->HasNormals() && mesh->HasTextureCoords(0) && !mesh->HasTangentsAndBitangents())
    {
      // Let's compute tangents ourselves
      vtkNew<vtkTriangleFilter> triangulate;
      triangulate->SetInputData(polyData);

      vtkNew<vtkPolyDataTangents> computeTangents;
      computeTangents->SetInputConnection(triangulate->GetOutputPort());

      computeTangents->Update();

      return computeTangents->GetOutput();
    }

    return polyData;
  }

  //----------------------------------------------------------------------------
  /**
   * Read the scene file
   */
  bool ReadScene(vtkResourceStream* stream, const char* filePath, [[maybe_unused]] const char* hint)
  {
    try
    {
      // Work around for https://github.com/assimp/assimp/issues/4620
      this->Importer.SetPropertyBool(AI_CONFIG_IMPORT_FBX_PRESERVE_PIVOTS, false);

      if (stream)
      {
#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 5, 20251016)
        stream->Seek(0, vtkResourceStream::SeekDirection::Begin);
        auto memStream = vtkMemoryResourceStream::SafeDownCast(stream);
        vtkNew<vtkMemoryResourceStream> localMemStream;
        if (!memStream)
        {
          // Copy to a mem stream if needed
          stream->Seek(0, vtkResourceStream::SeekDirection::End);
          const std::size_t size = stream->Tell();
          stream->Seek(0, vtkResourceStream::SeekDirection::Begin);
          std::vector<std::byte> tempBuffer;
          tempBuffer.resize(size);
          stream->Read(tempBuffer.data(), size);
          localMemStream->SetBuffer(std::move(tempBuffer));
          memStream = localMemStream;
        }
        this->Scene = this->Importer.ReadFileFromMemory(memStream->GetBuffer(),
          memStream->GetSize(), aiProcess_LimitBoneWeights | aiProcess_ValidateDataStructure, hint);
#else
        vtkErrorWithObjectMacro(
          this->Parent, "This version of VTK doesn't support reading memory stream with Assimp");
        return false;
#endif
      }
      else
      {
        this->Scene = this->Importer.ReadFile(
          std::string(filePath), aiProcess_LimitBoneWeights | aiProcess_ValidateDataStructure);
      }
    }
    catch (const DeadlyImportError& e)
    {
      vtkErrorWithObjectMacro(this->Parent, "Assimp exception: " << e.what());
      return false;
    }

    if (this->Scene)
    {
      // convert meshes to polyData
      this->Meshes.resize(this->Scene->mNumMeshes);
      for (unsigned int i = 0; i < this->Scene->mNumMeshes; i++)
      {
        this->Meshes[i] = this->CreateMesh(this->Scene->mMeshes[i]);
      }

      // read embedded textures
      this->EmbeddedTextures.resize(this->Scene->mNumTextures);
      for (unsigned int i = 0; i < this->Scene->mNumTextures; i++)
      {
        this->EmbeddedTextures[i] = this->CreateEmbeddedTexture(this->Scene->mTextures[i]);
      }

      // convert materials to properties
      this->Properties.resize(this->Scene->mNumMaterials);
      for (unsigned int i = 0; i < this->Scene->mNumMaterials; i++)
      {
        this->Properties[i] = this->CreateMaterial(this->Scene->mMaterials[i]);
      }
      return true;
    }
    else
    {
      vtkErrorWithObjectMacro(this->Parent, "Assimp failed to load: " << filePath);

      auto errorDescription = this->Importer.GetErrorString();
      vtkErrorWithObjectMacro(this->Parent, "Assimp error: " << errorDescription);
      return false;
    }
  }

  //----------------------------------------------------------------------------
  /**
   * Convert a ASSIMP 4x4 matrix to a VTK 4x4 matrix
   */
  void ConvertMatrix(const aiMatrix4x4& aMat, vtkMatrix4x4* vMat)
  {
    vMat->SetElement(0, 0, aMat.a1);
    vMat->SetElement(0, 1, aMat.a2);
    vMat->SetElement(0, 2, aMat.a3);
    vMat->SetElement(0, 3, aMat.a4);
    vMat->SetElement(1, 0, aMat.b1);
    vMat->SetElement(1, 1, aMat.b2);
    vMat->SetElement(1, 2, aMat.b3);
    vMat->SetElement(1, 3, aMat.b4);
    vMat->SetElement(2, 0, aMat.c1);
    vMat->SetElement(2, 1, aMat.c2);
    vMat->SetElement(2, 2, aMat.c3);
    vMat->SetElement(2, 3, aMat.c4);
    vMat->SetElement(3, 0, aMat.d1);
    vMat->SetElement(3, 1, aMat.d2);
    vMat->SetElement(3, 2, aMat.d3);
    vMat->SetElement(3, 3, aMat.d4);
  }

  //----------------------------------------------------------------------------
  /**
   * Check if node have IsNull set
   */
  bool IsNullNode(const aiNode* node) const
  {
    bool isNull = false;
    if (node->mMetaData)
    {
      node->mMetaData->Get("IsNull", isNull);
    }
    return isNull;
  }

  //----------------------------------------------------------------------------
  /**
   * Check if node name appears in an array of cameras
   */
  bool IsCameraNode(const aiNode* node) const
  {
    const std::span cameras(this->Scene->mCameras, this->Scene->mNumCameras);
    return std::ranges::any_of(
      cameras, [node](const aiCamera* camera) { return camera->mName == node->mName; });
  }

  //----------------------------------------------------------------------------
  /**
   * Check if node name appears in an array of lights
   */
  bool IsLightNode(const aiNode* node) const
  {
    const std::span lights(this->Scene->mLights, this->Scene->mNumLights);
    return std::ranges::any_of(
      lights, [node](const aiLight* light) { return light->mName == node->mName; });
  }

  //----------------------------------------------------------------------------
  /**
   * Add all the nodes below the given node to the armature, except camera and light nodes
   */
  void AddDescendantsToArmature(const aiNode* node)
  {
    for (const aiNode* child : std::span(node->mChildren, node->mNumChildren))
    {
      if (!this->IsNullNode(child) && !this->IsCameraNode(child) && !this->IsLightNode(child))
      {
        this->ArmatureBoneNames.emplace_back(child->mName.data);
      }
      this->AddDescendantsToArmature(child);
    }
  }

  //----------------------------------------------------------------------------
  /**
   * Build armature visualization from all bones in the scene
   */
  void BuildArmature(vtkRenderer* renderer)
  {
    // Collect all unique bone nodes across all meshes
    for (unsigned int i = 0; i < this->Scene->mNumMeshes; i++)
    {
      const aiMesh* mesh = this->Scene->mMeshes[i];
      for (unsigned int j = 0; j < mesh->mNumBones; j++)
      {
        this->ArmatureBoneNames.emplace_back(mesh->mBones[j]->mName.data);
      }
    }

    // Workaround for models containing skeleton without meshes which is common for gamedev models
    if (!this->Scene->HasMeshes())
    {
      this->AddDescendantsToArmature(this->Scene->mRootNode);
    }

    if (this->ArmatureBoneNames.empty())
    {
      return;
    }

    std::ranges::sort(this->ArmatureBoneNames);
    auto range = std::ranges::unique(this->ArmatureBoneNames);
    this->ArmatureBoneNames.erase(range.begin(), range.end());

    std::unordered_map<std::string, vtkIdType> boneToPointId;
    vtkNew<vtkPoints> points;
    vtkNew<vtkCellArray> vertices;

    for (const std::string& boneName : this->ArmatureBoneNames)
    {
      const vtkMatrix4x4* globalMat = this->NodeGlobalMatrix[boneName];
      double p[3] = { 0.0, 0.0, 0.0 };
      if (globalMat)
      {
        p[0] = globalMat->GetElement(0, 3);
        p[1] = globalMat->GetElement(1, 3);
        p[2] = globalMat->GetElement(2, 3);
      }
      const vtkIdType i = points->GetNumberOfPoints();
      points->InsertNextPoint(p);
      vertices->InsertNextCell(1, &i);
      boneToPointId[boneName] = i;
    }

    vtkNew<vtkCellArray> lines;
    for (const std::string& boneName : this->ArmatureBoneNames)
    {
      const aiNode* boneNode = this->Scene->mRootNode->FindNode(boneName.c_str());
      if (boneNode)
      {
        for (unsigned int child = 0; child < boneNode->mNumChildren; child++)
        {
          const std::string childName = boneNode->mChildren[child]->mName.data;
          auto it = boneToPointId.find(childName);
          if (it != boneToPointId.end())
          {
            vtkIdType lineIds[2] = { boneToPointId[boneName], it->second };
            lines->InsertNextCell(2, lineIds);
          }
        }
      }
    }

    this->ArmaturePolyData = vtkSmartPointer<vtkPolyData>::New();
    this->ArmaturePolyData->SetPoints(points);
    this->ArmaturePolyData->SetVerts(vertices);
    this->ArmaturePolyData->SetLines(lines);

    vtkNew<vtkPolyDataMapper> mapper;
    mapper->SetInputData(this->ArmaturePolyData);

    this->ArmatureActor = vtkSmartPointer<vtkActor>::New();
    this->ArmatureActor->SetMapper(mapper);
    this->ArmatureActor->GetProperty()->RenderPointsAsSpheresOn();
    this->ArmatureActor->GetProperty()->RenderLinesAsTubesOn();

    vtkNew<vtkInformation> info;
    info->Set(vtkF3DImporter::ACTOR_IS_ARMATURE(), 1);
    this->ArmatureActor->SetPropertyKeys(info);

    renderer->AddActor(this->ArmatureActor);
  }

  //----------------------------------------------------------------------------
  /**
   * Build recursively the node tree
   */
  void ImportNode(vtkRenderer* renderer, const aiNode* node, vtkMatrix4x4* parentMat, int level = 0)
  {
    const vtkNew<vtkMatrix4x4> mat;
    const vtkNew<vtkMatrix4x4> localMat;

    this->ConvertMatrix(node->mTransformation, localMat);

    vtkMatrix4x4::Multiply4x4(parentMat, localMat, mat);

    vtkNew<vtkActorCollection> actors;

    vtkIdType nPoints = 0;
    vtkIdType nCells = 0;

    for (unsigned int i = 0; i < node->mNumMeshes; i++)
    {
      vtkNew<vtkActor> actor;
      vtkNew<vtkPolyDataMapper> mapper;
      mapper->SetInputData(this->Meshes[node->mMeshes[i]]);
      mapper->SetColorModeToDirectScalars();

      actor->SetMapper(mapper);
      actor->SetUserMatrix(mat);
      actor->SetProperty(this->Properties[this->Scene->mMeshes[node->mMeshes[i]]->mMaterialIndex]);

      vtkPolyData* surface = vtkPolyDataMapper::SafeDownCast(actor->GetMapper())->GetInput();
      nPoints += surface->GetNumberOfPoints();
      nCells += surface->GetNumberOfCells();

      renderer->AddActor(actor);
      actors->AddItem(actor);
    }

    for (int i = 0; i < level; i++)
    {
      this->Description += " ";
    }
    this->Description += node->mName.C_Str();
    this->Description += "\n";

    if ((nPoints > 0) || (nCells > 0))
    {
      this->Description += "Number of points: ";
      this->Description += std::to_string(nPoints);
      this->Description += "\n";
      this->Description += "Number of cells: ";
      this->Description += std::to_string(nCells);
      this->Description += "\n";
    }

    this->NodeActors.insert({ node->mName.data, actors });
    this->NodeLocalMatrix.insert({ node->mName.data, localMat });
    this->NodeGlobalMatrix.insert({ node->mName.data, mat });

    for (unsigned int i = 0; i < node->mNumChildren; i++)
    {
      this->ImportNode(renderer, node->mChildren[i], mat, level + 1);
    }
  }

  //----------------------------------------------------------------------------
  /**
   * Build the node tree from the root
   */
  void ImportRoot(vtkRenderer* renderer)
  {
    if (this->Scene)
    {
      const vtkNew<vtkMatrix4x4> identity;
      this->Description += "Scene Graph:\n------------\n";
      this->ImportNode(renderer, this->Scene->mRootNode, identity);

      // even if there is no animation, the bones needs to be updated
      this->UpdateBones();

      // Build armature visualization if requested
      if (this->Parent->GetImportArmature())
      {
        this->BuildArmature(renderer);
      }
    }
  }

  //----------------------------------------------------------------------------
  /**
   * Update the actors matrix from the computed transformations
   */
  void UpdateNodeTransform(const aiNode* node, const vtkMatrix4x4* parentMat)
  {
    const vtkSmartPointer<vtkMatrix4x4> localMat = this->NodeLocalMatrix[node->mName.data];

    const vtkNew<vtkMatrix4x4> mat;
    vtkMatrix4x4::Multiply4x4(parentMat, localMat, mat);

    this->NodeGlobalMatrix[node->mName.data] = mat;

    // update current node actors
    vtkActorCollection* actors = this->NodeActors[node->mName.data];
    actors->InitTraversal();

    vtkActor* actor = nullptr;
    while ((actor = actors->GetNextActor()) != nullptr)
    {
      actor->SetUserMatrix(mat);
    }

    for (unsigned int i = 0; i < node->mNumChildren; i++)
    {
      this->UpdateNodeTransform(node->mChildren[i], mat);
    }
  }

  void UpdateCameras()
  {
    for (auto& cam : this->Cameras)
    {
      vtkMatrix4x4* mat = this->NodeGlobalMatrix[cam.first];
      vtkNew<vtkTransform> transform;
      transform->SetMatrix(mat);

      // Copy non transformed camera into transformed camera
      cam.second.second->DeepCopy(cam.second.first);

      // Transform the camera
      cam.second.second->ApplyTransform(transform);
    }
  }

  //----------------------------------------------------------------------------
  /**
   * Update lights position
   */
  void UpdateLights()
  {
    for (auto& light : this->Lights)
    {
      light.second->SetTransformMatrix(this->NodeGlobalMatrix[light.first]);
    }
  }

  //----------------------------------------------------------------------------
  /**
   * Update bones information for skinning
   */
  void UpdateBones()
  {
    for (auto& pairsActor : NodeActors)
    {
      vtkActorCollection* actors = pairsActor.second;
      actors->InitTraversal();

      vtkActor* actor = nullptr;
      while ((actor = actors->GetNextActor()) != nullptr)
      {
        vtkPolyDataMapper* mapper = vtkPolyDataMapper::SafeDownCast(actor->GetMapper());

        if (mapper)
        {
          vtkPolyData* polyData = mapper->GetInput();

          if (polyData)
          {
            vtkStringArray* bonesList =
              vtkStringArray::SafeDownCast(polyData->GetFieldData()->GetAbstractArray("Bones"));
            const vtkDoubleArray* bonesTransform = vtkDoubleArray::SafeDownCast(
              polyData->GetFieldData()->GetArray("InverseBindMatrices"));
            if (bonesList && bonesTransform)
            {
              const vtkIdType nbBones = bonesList->GetNumberOfValues();

              if (nbBones > 0)
              {
                std::vector<float> vec;
                vec.reserve(16 * nbBones);

                vtkNew<vtkMatrix4x4> inverseRoot;
                actor->GetUserMatrix()->DeepCopy(inverseRoot);
                inverseRoot->Invert();

                for (vtkIdType i = 0; i < nbBones; i++)
                {
                  const std::string boneName = bonesList->GetValue(i);

                  vtkNew<vtkMatrix4x4> boneMat;
                  bonesTransform->GetTypedTuple(i, boneMat->GetData());

                  auto globalMatrix = this->NodeGlobalMatrix[boneName];

                  if (globalMatrix)
                  {
                    vtkMatrix4x4::Multiply4x4(globalMatrix, boneMat, boneMat);
                  }
                  else
                  {
                    vtkWarningWithObjectMacro(
                      this->Parent, "Cannot find global matrix of bone " << boneName);
                  }

                  vtkMatrix4x4::Multiply4x4(inverseRoot, boneMat, boneMat);

                  for (int j = 0; j < 4; j++)
                  {
                    for (int k = 0; k < 4; k++)
                    {
                      vec.push_back(static_cast<float>(boneMat->GetElement(k, j)));
                    }
                  }
                }

                vtkShaderProperty* shaderProp = actor->GetShaderProperty();
                vtkUniforms* uniforms = shaderProp->GetVertexCustomUniforms();
                uniforms->RemoveAllUniforms();
                uniforms->SetUniformMatrix4x4v(
                  "jointMatrices", static_cast<int>(nbBones), vec.data());
              }
            }
          }
        }
      }
    }

    // Update armature actor joint positions
    if (this->ArmatureActor)
    {
      vtkNew<vtkPoints> points;
      points->SetNumberOfPoints(static_cast<vtkIdType>(this->ArmatureBoneNames.size()));
      for (vtkIdType i = 0; i < static_cast<vtkIdType>(this->ArmatureBoneNames.size()); i++)
      {
        const vtkMatrix4x4* globalMat = this->NodeGlobalMatrix[this->ArmatureBoneNames[i]];
        double p[3] = { 0.0, 0.0, 0.0 };
        if (globalMat)
        {
          p[0] = globalMat->GetElement(0, 3);
          p[1] = globalMat->GetElement(1, 3);
          p[2] = globalMat->GetElement(2, 3);
        }
        points->SetPoint(i, p);
      }
      this->ArmaturePolyData->SetPoints(points);
    }
  }

  Assimp::Importer Importer;
  const aiScene* Scene = nullptr;
  std::string Description;
  std::vector<vtkSmartPointer<vtkPolyData>> Meshes;
  std::vector<vtkSmartPointer<vtkProperty>> Properties;
  std::vector<vtkSmartPointer<vtkTexture>> EmbeddedTextures;
  std::set<vtkIdType> EnabledAnimations; // indices of currently enabled animations
  std::vector<std::pair<std::string, vtkSmartPointer<vtkLight>>> Lights;
  std::vector<
    std::pair<std::string, std::pair<vtkSmartPointer<vtkCamera>, vtkSmartPointer<vtkCamera>>>>
    Cameras;
  vtkIdType ActiveCameraIndex = -1;
  std::unordered_map<std::string, vtkSmartPointer<vtkActorCollection>> NodeActors;
  std::unordered_map<std::string, vtkSmartPointer<vtkMatrix4x4>> NodeLocalMatrix;
  std::unordered_map<std::string, vtkSmartPointer<vtkMatrix4x4>> NodeGlobalMatrix;
  vtkSmartPointer<vtkActor> ArmatureActor;
  vtkSmartPointer<vtkPolyData> ArmaturePolyData;
  std::vector<std::string> ArmatureBoneNames;
  vtkF3DAssimpImporter* Parent;
};

//----------------------------------------------------------------------------
vtkF3DAssimpImporter::vtkF3DAssimpImporter()
  : Internals(new vtkF3DAssimpImporter::vtkInternals(this))
{
  this->ImportArmatureOn();
}

//----------------------------------------------------------------------------
vtkF3DAssimpImporter::~vtkF3DAssimpImporter() = default;

//----------------------------------------------------------------------------
int vtkF3DAssimpImporter::ImportBegin()
{
  return this->Internals->ReadScene(
    this->GetStream(), this->GetFileName(), this->MemoryHint.c_str());
}

//----------------------------------------------------------------------------
void vtkF3DAssimpImporter::ImportActors(vtkRenderer* renderer)
{
  this->Internals->ImportRoot(renderer);

  // Record all actors imported from internals to importer itself
  for (auto& pair : this->Internals->NodeActors)
  {
    vtkCollectionSimpleIterator ait;
    pair.second->InitTraversal(ait);
    while (auto* actor = pair.second->GetNextActor(ait))
    {
      this->ActorCollection->AddItem(actor);
    }
  }

  if (this->Internals->ArmatureActor)
  {
    this->ActorCollection->AddItem(this->Internals->ArmatureActor);
  }
}

//----------------------------------------------------------------------------
std::string vtkF3DAssimpImporter::GetOutputsDescription()
{
  return this->Internals->Description;
}

//----------------------------------------------------------------------------
bool vtkF3DAssimpImporter::UpdateAtTimeValue(double timeValue)
{
  if (this->Internals->EnabledAnimations.empty())
  {
    return true;
  }

  const Assimp::Interpolator<aiVectorKey> vectorInterpolator;
  const Assimp::Interpolator<aiQuatKey> quaternionInterpolator;

  for (const vtkIdType activeAnimation : this->Internals->EnabledAnimations)
  {
    assert(activeAnimation < this->GetNumberOfAnimations());

    const aiAnimation* anim = this->Internals->Scene->mAnimations[activeAnimation];

    // get the animation tick
    double fps = anim->mTicksPerSecond;
    if (fps == 0.0)
    {
      fps = 1.0;
    }

    const double tick = timeValue * fps;

    for (unsigned int nodeChannelId = 0; nodeChannelId < anim->mNumChannels; nodeChannelId++)
    {
      aiNodeAnim* nodeAnim = anim->mChannels[nodeChannelId];

      aiVector3D translation;
      aiVector3D scaling;
      aiQuaternion quaternion;

      const aiVectorKey* positionKey = std::lower_bound(nodeAnim->mPositionKeys,
        nodeAnim->mPositionKeys + nodeAnim->mNumPositionKeys, tick,
        [](const aiVectorKey& key, const double& time) { return key.mTime < time; });

      if (positionKey == nodeAnim->mPositionKeys)
      {
        translation = positionKey->mValue;
      }
      else if (positionKey == nodeAnim->mPositionKeys + nodeAnim->mNumPositionKeys)
      {
        translation = (positionKey - 1)->mValue;
      }
      else
      {
        const aiVectorKey* prev = positionKey - 1;
        const ai_real d = (tick - prev->mTime) / (positionKey->mTime - prev->mTime);
        vectorInterpolator(translation, *prev, *positionKey, d);
      }

      const aiQuatKey* rotationKey = std::lower_bound(nodeAnim->mRotationKeys,
        nodeAnim->mRotationKeys + nodeAnim->mNumRotationKeys, tick,
        [](const aiQuatKey& key, const double& time) { return key.mTime < time; });

      if (rotationKey == nodeAnim->mRotationKeys)
      {
        quaternion = rotationKey->mValue;
      }
      else if (rotationKey == nodeAnim->mRotationKeys + nodeAnim->mNumRotationKeys)
      {
        quaternion = (rotationKey - 1)->mValue;
      }
      else
      {
        const aiQuatKey* prev = rotationKey - 1;
        const ai_real d = (tick - prev->mTime) / (rotationKey->mTime - prev->mTime);
        quaternionInterpolator(quaternion, *prev, *rotationKey, d);
      }

      const aiVectorKey* scalingKey =
        std::lower_bound(nodeAnim->mScalingKeys, nodeAnim->mScalingKeys + nodeAnim->mNumScalingKeys,
          tick, [](const aiVectorKey& key, const double& time) { return key.mTime < time; });

      if (scalingKey == nodeAnim->mScalingKeys)
      {
        scaling = scalingKey->mValue;
      }
      else if (scalingKey == nodeAnim->mScalingKeys + nodeAnim->mNumScalingKeys)
      {
        scaling = (scalingKey - 1)->mValue;
      }
      else
      {
        const aiVectorKey* prev = scalingKey - 1;
        const ai_real d = (tick - prev->mTime) / (scalingKey->mTime - prev->mTime);
        vectorInterpolator(scaling, *prev, *scalingKey, d);
      }

      vtkMatrix4x4* transform = this->Internals->NodeLocalMatrix[nodeAnim->mNodeName.data];

      if (transform)
      {
        // Initialize quaternion
        vtkQuaternion<double> rotation;
        rotation.Set(quaternion.w, quaternion.x, quaternion.y, quaternion.z);
        rotation.Normalize();

        double rotationMatrix[3][3];
        rotation.ToMatrix3x3(rotationMatrix);

        // Apply transformations
        for (int i = 0; i < 3; i++)
        {
          for (int j = 0; j < 3; j++)
          {
            transform->SetElement(i, j, scaling[j] * rotationMatrix[i][j]);
          }
          transform->SetElement(i, 3, translation[i]);
        }
      }
    }
  }

  const vtkNew<vtkMatrix4x4> identity;
  this->Internals->UpdateNodeTransform(this->Internals->Scene->mRootNode, identity);

  this->Internals->UpdateBones();
  this->Internals->UpdateCameras();
  this->Internals->UpdateLights();
  return true;
}

//----------------------------------------------------------------------------
vtkIdType vtkF3DAssimpImporter::GetNumberOfAnimations()
{
  return this->Internals->Scene ? this->Internals->Scene->mNumAnimations : 0;
}

//----------------------------------------------------------------------------
std::string vtkF3DAssimpImporter::GetAnimationName(vtkIdType animationIndex)
{
  assert(animationIndex < this->GetNumberOfAnimations());
  assert(animationIndex >= 0);
  return this->Internals->Scene->mAnimations[animationIndex]->mName.C_Str();
}

//----------------------------------------------------------------------------
void vtkF3DAssimpImporter::EnableAnimation(vtkIdType animationIndex)
{
  assert(animationIndex < this->GetNumberOfAnimations());
  assert(animationIndex >= 0);
  this->Internals->EnabledAnimations.insert(animationIndex);
}

//----------------------------------------------------------------------------
void vtkF3DAssimpImporter::DisableAnimation(vtkIdType animationIndex)
{
  assert(animationIndex < this->GetNumberOfAnimations());
  assert(animationIndex >= 0);
  this->Internals->EnabledAnimations.erase(animationIndex);
}

//----------------------------------------------------------------------------
bool vtkF3DAssimpImporter::IsAnimationEnabled(vtkIdType animationIndex)
{
  assert(animationIndex < this->GetNumberOfAnimations());
  assert(animationIndex >= 0);
  return this->Internals->EnabledAnimations.count(animationIndex) > 0;
}

//----------------------------------------------------------------------------
bool vtkF3DAssimpImporter::GetTemporalInformation(
  vtkIdType animationIndex, double timeRange[2], int& nbTimeSteps, vtkDoubleArray* timeSteps)
{
  assert(animationIndex < this->GetNumberOfAnimations());
  assert(animationIndex >= 0);

  const double duration = this->Internals->Scene->mAnimations[animationIndex]->mDuration;
  double fps = this->Internals->Scene->mAnimations[animationIndex]->mTicksPerSecond;
  if (fps == 0.0)
  {
    fps = 1.0;
  }

  this->Internals->Description += "Animation \"";
  this->Internals->Description += this->GetAnimationName(animationIndex);
  this->Internals->Description += "\": ";
  this->Internals->Description += std::to_string(duration);
  this->Internals->Description += " ticks, ";
  this->Internals->Description += std::to_string(fps);
  this->Internals->Description += " fps.\n";

  timeRange[0] = 0.0;
  timeRange[1] = duration / fps;

  std::set<double> timeStepSet;

  const aiAnimation* anim = this->Internals->Scene->mAnimations[animationIndex];
  for (unsigned int channel = 0; channel < anim->mNumChannels; channel++)
  {
    const aiNodeAnim* nodeAnim = anim->mChannels[channel];

    for (unsigned int positionIndex = 0; positionIndex < nodeAnim->mNumPositionKeys;
         positionIndex++)
    {
      timeStepSet.insert(nodeAnim->mPositionKeys[positionIndex].mTime / anim->mTicksPerSecond);
    }

    for (unsigned int rotationIndex = 0; rotationIndex < nodeAnim->mNumRotationKeys;
         rotationIndex++)
    {
      timeStepSet.insert(nodeAnim->mRotationKeys[rotationIndex].mTime / anim->mTicksPerSecond);
    }

    for (unsigned int scalingIndex = 0; scalingIndex < nodeAnim->mNumScalingKeys; scalingIndex++)
    {
      timeStepSet.insert(nodeAnim->mScalingKeys[scalingIndex].mTime / anim->mTicksPerSecond);
    }
  }

  // Mesh and morph animation are not supported for now, no need to get time steps from it.

  nbTimeSteps = static_cast<int>(timeStepSet.size());
  timeSteps->SetNumberOfTuples(nbTimeSteps);

  int index = 0;
  for (const double it : timeStepSet)
  {
    timeSteps->SetValue(index, it);
    index++;
  }

  return true;
}

//----------------------------------------------------------------------------
vtkIdType vtkF3DAssimpImporter::GetNumberOfCameras()
{
  return this->Internals->Cameras.size();
}

//----------------------------------------------------------------------------
std::string vtkF3DAssimpImporter::GetCameraName(vtkIdType camIndex)
{
  return this->Internals->Cameras[camIndex].first;
}

//----------------------------------------------------------------------------
void vtkF3DAssimpImporter::SetCamera(vtkIdType camIndex)
{
  this->Internals->ActiveCameraIndex = camIndex;
}

//----------------------------------------------------------------------------
void vtkF3DAssimpImporter::ImportCameras(vtkRenderer* renderer)
{
  this->Internals->ImportCameras(renderer);
}

//----------------------------------------------------------------------------
void vtkF3DAssimpImporter::ImportLights(vtkRenderer* renderer)
{
  this->Internals->ImportLights(renderer);
}

//------------------------------------------------------------------------------
bool vtkF3DAssimpImporter::CanReadFile(vtkResourceStream* stream)
{
  std::string unused;
  return vtkF3DAssimpImporter::CanReadFile(stream, unused);
}

//------------------------------------------------------------------------------
bool vtkF3DAssimpImporter::CanReadFile(vtkResourceStream* stream, std::string& hint)
{
  if (!stream)
  {
    return false;
  }

  // FBX: Kaydara FBX Binary \0
  stream->Seek(0, vtkResourceStream::SeekDirection::Begin);
  constexpr std::string_view fbxMagic{ "Kaydara FBX Binary  \0", 21 };
  std::array<char, 21> magic;
  if (stream->Read(&magic, magic.size()) == magic.size())
  {
    if (std::string_view(magic.data(), magic.size()) == fbxMagic)
    {
      hint = "fbx";
      return true;
    }
  }

  // DirectX: xof
  stream->Seek(0, vtkResourceStream::SeekDirection::Begin);
  constexpr std::string_view xMagic{ "xof ", 4 };
  std::array<char, 4> magic2;
  if (stream->Read(&magic2, magic2.size()) == magic2.size())
  {
    if (std::string_view(magic2.data(), magic2.size()) == xMagic)
    {
      hint = "x";
      return true;
    }
  }

  // 3mf: Actually a ZIP archive, this is the only ZIP based format we support
  // so this is not a problem for now
  // 50 4B 03 04
  stream->Seek(0, vtkResourceStream::SeekDirection::Begin);
  uint32_t magic3;
  if (stream->Read(&magic3, sizeof(magic3)) == sizeof(magic3))
  {
    if (magic3 == 0x04034b50)
    {
      hint = "3mf";
      return true;
    }
  }

  // both COLLADA and AMF are XML-based
  // check if the first line starts with <?xml version="1.0"
  // skip comments
  // then check if the next line starts with <COLLADA> or <amf> tags
  stream->Seek(0, vtkResourceStream::SeekDirection::Begin);
  vtkNew<vtkResourceParser> parser;
  parser->SetStream(stream);
  std::string line;
  if (parser->ReadLine(line) == vtkParseResult::EndOfLine)
  {
    if (line.starts_with(R"(<?xml version="1.0")"))
    {
      // skip comments
      while (parser->ReadLine(line) == vtkParseResult::EndOfLine)
      {
        if (line.starts_with("<!--"))
        {
          continue;
        }
        if (line.starts_with("<COLLADA"))
        {
          hint = "dae";
          return true;
        }
        if (line.starts_with("<amf"))
        {
          hint = "amf";
          return true;
        }
        break;
      }
    }
  }

  // FBX ASCII detection
  // skips comments and blank lines
  // searches for line starting with FBXHeaderExtension:
  // based on the example file linked below
  // https://download.autodesk.com/us/fbx/sdkdocs/fbx_sdk_help/files/fbxsdkprog/WS1a9193826455f5ff-150b16da11960d83164-6b83.htm

  // generous upper bound, there's usually only around 5 comment lines.
  constexpr int fbxAsciiMaxLines = 32;
  parser->Seek(0, vtkResourceStream::SeekDirection::Begin);
  if (parser->ReadLine(line) == vtkParseResult::EndOfLine)
  {
    if (line.starts_with("; FBX"))
    {
      int lineCount = 1;
      while (lineCount < fbxAsciiMaxLines && parser->ReadLine(line) == vtkParseResult::EndOfLine)
      {
        lineCount++;
        if (line.starts_with(";"))
        {
          continue;
        }
        // first line after comments is usually blank
        if (line.empty())
        {
          continue;
        }
        if (line.starts_with("FBXHeaderExtension:"))
        {
          hint = "fbx";
          return true;
        }
        break;
      }
    }
  }

  /* DXF:
   * 0
   * SECTION
   * 2
   * HEADER
   */
  parser->Seek(0, vtkResourceStream::SeekDirection::Begin);
  std::string line1, line2, line3, line4;
  if (parser->ReadLine(line1) == vtkParseResult::EndOfLine &&
    parser->ReadLine(line2) == vtkParseResult::EndOfLine &&
    parser->ReadLine(line3) == vtkParseResult::EndOfLine &&
    parser->ReadLine(line4) == vtkParseResult::EndOfLine)
  {

    auto ltrim = [](std::string& dxfLine)
    {
      dxfLine.erase(dxfLine.begin(),
        std::ranges::find_if(dxfLine, [](unsigned char ch) { return !std::isspace(ch); }));
    };

    ltrim(line1);
    ltrim(line2);
    ltrim(line3);
    ltrim(line4);

    if (line1.starts_with("0") && line2.starts_with("SECTION") && line3.starts_with("2") &&
      (line4.starts_with("HEADER") || line4.starts_with("ENTITIES")))
    {
      hint = "dxf";
      return true;
    }
  }

  /* OFF:
   * OFF
   */
  parser->Seek(0, vtkResourceStream::SeekDirection::Begin);
  if (parser->ReadLine(line1) == vtkParseResult::EndOfLine)
  {
    if (line1.starts_with("OFF"))
    {
      hint = "off";
      return true;
    }
  }

  return false;
}
