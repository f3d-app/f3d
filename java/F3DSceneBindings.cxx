#include "F3DJavaBindings.h"

#include <app_f3d_F3D_Scene.h>

#include <scene.h>
#include <types.h>

#include <filesystem>

static std::vector<std::string> JavaListToStringVector(JNIEnv* env, jobject list)
{
  std::vector<std::string> vec;

  const JniLocalRef<jclass> listClass(env, env->GetObjectClass(list));
  jmethodID sizeMethod = env->GetMethodID(listClass, "size", "()I");
  jmethodID getMethod = env->GetMethodID(listClass, "get", "(I)Ljava/lang/Object;");

  const jint size = env->CallIntMethod(list, sizeMethod);

  for (jint i = 0; i < size; i++)
  {
    const JniLocalRef<jstring> jstr(
      env, static_cast<jstring>(env->CallObjectMethod(list, getMethod, i)));
    if (jstr.get())
    {
      const JniUTFString str(env, jstr);
      vec.push_back(str.c_str());
    }
  }

  return vec;
}

static f3d::mesh_t JavaMeshToCppMesh(JNIEnv* env, jobject jmesh)
{
  f3d::mesh_t cppMesh;

  const JniLocalRef<jclass> meshClass(env, env->GetObjectClass(jmesh));

  jfieldID pointsField = env->GetFieldID(meshClass, "points", "[F");
  jfieldID normalsField = env->GetFieldID(meshClass, "normals", "[F");
  jfieldID textureCoordinatesField = env->GetFieldID(meshClass, "textureCoordinates", "[F");
  jfieldID faceSidesField = env->GetFieldID(meshClass, "faceSides", "[I");
  jfieldID faceIndicesField = env->GetFieldID(meshClass, "faceIndices", "[I");

  jfloatArray pointsArray = static_cast<jfloatArray>(env->GetObjectField(jmesh, pointsField));
  jfloatArray normalsArray = static_cast<jfloatArray>(env->GetObjectField(jmesh, normalsField));
  jfloatArray textureCoordinatesArray =
    static_cast<jfloatArray>(env->GetObjectField(jmesh, textureCoordinatesField));
  jintArray faceSidesArray = static_cast<jintArray>(env->GetObjectField(jmesh, faceSidesField));
  jintArray faceIndicesArray = static_cast<jintArray>(env->GetObjectField(jmesh, faceIndicesField));

  if (pointsArray)
  {
    const jsize pointsLen = env->GetArrayLength(pointsArray);
    float* pointsData = env->GetFloatArrayElements(pointsArray, nullptr);
    cppMesh.points.assign(pointsData, pointsData + pointsLen);
    env->ReleaseFloatArrayElements(pointsArray, pointsData, 0);
  }

  if (normalsArray)
  {
    const jsize normalsLen = env->GetArrayLength(normalsArray);
    float* normalsData = env->GetFloatArrayElements(normalsArray, nullptr);
    cppMesh.normals.assign(normalsData, normalsData + normalsLen);
    env->ReleaseFloatArrayElements(normalsArray, normalsData, 0);
  }

  if (textureCoordinatesArray)
  {
    const jsize texCoordsLen = env->GetArrayLength(textureCoordinatesArray);
    float* texCoordsData = env->GetFloatArrayElements(textureCoordinatesArray, nullptr);
    cppMesh.texture_coordinates.assign(texCoordsData, texCoordsData + texCoordsLen);
    env->ReleaseFloatArrayElements(textureCoordinatesArray, texCoordsData, 0);
  }

  if (faceSidesArray)
  {
    const jsize faceSidesLen = env->GetArrayLength(faceSidesArray);
    int* faceSidesData = env->GetIntArrayElements(faceSidesArray, nullptr);
    cppMesh.face_sides.assign(faceSidesData, faceSidesData + faceSidesLen);
    env->ReleaseIntArrayElements(faceSidesArray, faceSidesData, 0);
  }

  if (faceIndicesArray)
  {
    const jsize faceIndicesLen = env->GetArrayLength(faceIndicesArray);
    int* faceIndicesData = env->GetIntArrayElements(faceIndicesArray, nullptr);
    cppMesh.face_indices.assign(faceIndicesData, faceIndicesData + faceIndicesLen);
    env->ReleaseIntArrayElements(faceIndicesArray, faceIndicesData, 0);
  }

  return cppMesh;
}

static f3d::light_state_t JavaLightStateToCppLightState(JNIEnv* env, jobject jlightState)
{
  f3d::light_state_t cppLightState;

  const JniLocalRef<jclass> lightStateClass(env, env->GetObjectClass(jlightState));

  jfieldID typeField = env->GetFieldID(lightStateClass, "type", "Lapp/f3d/F3D/Types$LightType;");
  jfieldID positionField = env->GetFieldID(lightStateClass, "position", "[D");
  jfieldID colorField = env->GetFieldID(lightStateClass, "color", "[D");
  jfieldID directionField = env->GetFieldID(lightStateClass, "direction", "[D");
  jfieldID positionalLightField = env->GetFieldID(lightStateClass, "positionalLight", "Z");
  jfieldID intensityField = env->GetFieldID(lightStateClass, "intensity", "D");
  jfieldID switchStateField = env->GetFieldID(lightStateClass, "switchState", "Z");
  jfieldID castShadowsField = env->GetFieldID(lightStateClass, "castShadows", "Z");

  const JniLocalRef<jobject> jtype(env, env->GetObjectField(jlightState, typeField));
  const JniLocalRef<jclass> typeEnumClass(env, env->GetObjectClass(jtype));
  jmethodID ordinalMethod = env->GetMethodID(typeEnumClass, "ordinal", "()I");
  const jint typeOrdinal = env->CallIntMethod(jtype, ordinalMethod);

  switch (typeOrdinal)
  {
    case 0:
      cppLightState.type = f3d::light_type::HEADLIGHT;
      break;
    case 1:
      cppLightState.type = f3d::light_type::CAMERA_LIGHT;
      break;
    default:
      cppLightState.type = f3d::light_type::SCENE_LIGHT;
      break;
  }

  const JniLocalRef<jdoubleArray> jposition(
    env, static_cast<jdoubleArray>(env->GetObjectField(jlightState, positionField)));
  if (jposition.get())
  {
    double* posData = env->GetDoubleArrayElements(jposition, nullptr);
    cppLightState.position = { posData[0], posData[1], posData[2] };
    env->ReleaseDoubleArrayElements(jposition, posData, 0);
  }

  const JniLocalRef<jdoubleArray> jcolor(
    env, static_cast<jdoubleArray>(env->GetObjectField(jlightState, colorField)));
  if (jcolor.get())
  {
    double* colorData = env->GetDoubleArrayElements(jcolor, nullptr);
    cppLightState.color = { colorData[0], colorData[1], colorData[2] };
    env->ReleaseDoubleArrayElements(jcolor, colorData, 0);
  }

  const JniLocalRef<jdoubleArray> jdirection(
    env, static_cast<jdoubleArray>(env->GetObjectField(jlightState, directionField)));
  if (jdirection.get())
  {
    double* dirData = env->GetDoubleArrayElements(jdirection, nullptr);
    cppLightState.direction = { dirData[0], dirData[1], dirData[2] };
    env->ReleaseDoubleArrayElements(jdirection, dirData, 0);
  }

  cppLightState.positionalLight = env->GetBooleanField(jlightState, positionalLightField);
  cppLightState.intensity = env->GetDoubleField(jlightState, intensityField);
  cppLightState.switchState = env->GetBooleanField(jlightState, switchStateField);
  cppLightState.castShadows = env->GetBooleanField(jlightState, castShadowsField);

  return cppLightState;
}

extern "C"
{
  JNIEXPORT jobject JAVA_BIND(Scene, add)(JNIEnv* env, jobject self, jstring path)
  {
    if (!path)
    {
      return self;
    }

    const JniUTFString str(env, path);
    try
    {
      GetEngine(env, self)->getScene().add(str.c_str());
    }
    catch (const f3d::scene::load_failure_exception& e)
    {
      F3DThrowJavaException(env, "app/f3d/F3D/Scene$LoadFailureException", e.what());
    }
    return self;
  }

  JNIEXPORT jobject JAVA_BIND(Scene, addAll)(JNIEnv* env, jobject self, jobject paths)
  {
    if (!paths)
    {
      return self;
    }

    const std::vector<std::string> vec = JavaListToStringVector(env, paths);
    try
    {
      GetEngine(env, self)->getScene().add(vec);
    }
    catch (const f3d::scene::load_failure_exception& e)
    {
      F3DThrowJavaException(env, "app/f3d/F3D/Scene$LoadFailureException", e.what());
    }
    return self;
  }

  JNIEXPORT jobject JAVA_BIND(Scene, addMesh)(JNIEnv* env, jobject self, jobject mesh)
  {
    if (!mesh)
    {
      return self;
    }

    const f3d::mesh_t cppMesh = JavaMeshToCppMesh(env, mesh);
    try
    {
      GetEngine(env, self)->getScene().add(cppMesh);
    }
    catch (const f3d::scene::load_failure_exception& e)
    {
      F3DThrowJavaException(env, "app/f3d/F3D/Scene$LoadFailureException", e.what());
    }
    return self;
  }

  JNIEXPORT jobject JAVA_BIND(Scene, addBuffer)(JNIEnv* env, jobject self, jbyteArray buffer)
  {
    const jsize bufferLen = env->GetArrayLength(buffer);
    jbyte* bufferData = env->GetByteArrayElements(buffer, nullptr);
    if (!bufferData || bufferLen <= 0)
    {
      return self;
    }

    try
    {
      GetEngine(env, self)->getScene().add(
        reinterpret_cast<std::byte*>(bufferData), static_cast<size_t>(bufferLen));
    }
    catch (const f3d::scene::load_failure_exception& e)
    {
      F3DThrowJavaException(env, "app/f3d/F3D/Scene$LoadFailureException", e.what());
    }
    env->ReleaseByteArrayElements(buffer, bufferData, 0);
    return self;
  }

  JNIEXPORT jobject JAVA_BIND(Scene, clear)(JNIEnv* env, jobject self)
  {
    GetEngine(env, self)->getScene().clear();
    return self;
  }

  JNIEXPORT jobject JAVA_BIND(Scene, getAddedFiles)(JNIEnv* env, jobject self)
  {
    const std::vector<std::filesystem::path> files =
      GetEngine(env, self)->getScene().getAddedFiles();
    std::vector<std::string> fileStrings;
    fileStrings.reserve(files.size());
    for (const std::filesystem::path& file : files)
    {
      fileStrings.push_back(file.string());
    }
    return CreateStringList(env, fileStrings);
  }

  JNIEXPORT jint JAVA_BIND(Scene, addLight)(JNIEnv* env, jobject self, jobject lightState)
  {
    if (!lightState)
    {
      return -1;
    }

    const f3d::light_state_t cppLightState = JavaLightStateToCppLightState(env, lightState);
    try
    {
      return GetEngine(env, self)->getScene().addLight(cppLightState);
    }
    catch (const f3d::scene::light_exception& e)
    {
      F3DThrowJavaException(env, "app/f3d/F3D/Scene$LightException", e.what());
      return -1;
    }
  }

  JNIEXPORT jint JAVA_BIND(Scene, getLightCount)(JNIEnv* env, jobject self)
  {
    return GetEngine(env, self)->getScene().getLightCount();
  }

  JNIEXPORT jobject JAVA_BIND(Scene, getLight)(JNIEnv* env, jobject self, jint index)
  {
    try
    {
      f3d::light_state_t cppLightState = GetEngine(env, self)->getScene().getLight(index);

      const JniLocalRef<jclass> lightStateClass(
        env, env->FindClass("app/f3d/F3D/Types$LightState"));
      jmethodID constructor = env->GetMethodID(lightStateClass, "<init>", "()V");
      // Not wrapped in JniLocalRef: this is the return value, and its local reference
      // must remain valid until it crosses back into the JVM after this function returns.
      jobject jlightState = env->NewObject(lightStateClass, constructor);

      const JniLocalRef<jclass> typeEnumClass(env, env->FindClass("app/f3d/F3D/Types$LightType"));
      jfieldID enumFieldID;

      switch (cppLightState.type)
      {
        case f3d::light_type::HEADLIGHT:
          enumFieldID =
            env->GetStaticFieldID(typeEnumClass, "HEADLIGHT", "Lapp/f3d/F3D/Types$LightType;");
          break;
        case f3d::light_type::CAMERA_LIGHT:
          enumFieldID =
            env->GetStaticFieldID(typeEnumClass, "CAMERA_LIGHT", "Lapp/f3d/F3D/Types$LightType;");
          break;
        default:
          enumFieldID =
            env->GetStaticFieldID(typeEnumClass, "SCENE_LIGHT", "Lapp/f3d/F3D/Types$LightType;");
          break;
      }

      const JniLocalRef<jobject> jtype(env, env->GetStaticObjectField(typeEnumClass, enumFieldID));
      jfieldID typeField =
        env->GetFieldID(lightStateClass, "type", "Lapp/f3d/F3D/Types$LightType;");
      env->SetObjectField(jlightState, typeField, jtype);

      const JniLocalRef<jdoubleArray> jposition(env, env->NewDoubleArray(3));
      double posData[] = { cppLightState.position[0], cppLightState.position[1],
        cppLightState.position[2] };
      env->SetDoubleArrayRegion(jposition, 0, 3, posData);
      jfieldID positionField = env->GetFieldID(lightStateClass, "position", "[D");
      env->SetObjectField(jlightState, positionField, jposition);

      const JniLocalRef<jdoubleArray> jcolor(env, env->NewDoubleArray(3));
      double colorData[] = { cppLightState.color[0], cppLightState.color[1],
        cppLightState.color[2] };
      env->SetDoubleArrayRegion(jcolor, 0, 3, colorData);
      jfieldID colorField = env->GetFieldID(lightStateClass, "color", "[D");
      env->SetObjectField(jlightState, colorField, jcolor);

      const JniLocalRef<jdoubleArray> jdirection(env, env->NewDoubleArray(3));
      double dirData[] = { cppLightState.direction[0], cppLightState.direction[1],
        cppLightState.direction[2] };
      env->SetDoubleArrayRegion(jdirection, 0, 3, dirData);
      jfieldID directionField = env->GetFieldID(lightStateClass, "direction", "[D");
      env->SetObjectField(jlightState, directionField, jdirection);

      jfieldID positionalLightField = env->GetFieldID(lightStateClass, "positionalLight", "Z");
      env->SetBooleanField(jlightState, positionalLightField, cppLightState.positionalLight);

      jfieldID intensityField = env->GetFieldID(lightStateClass, "intensity", "D");
      env->SetDoubleField(jlightState, intensityField, cppLightState.intensity);

      jfieldID switchStateField = env->GetFieldID(lightStateClass, "switchState", "Z");
      env->SetBooleanField(jlightState, switchStateField, cppLightState.switchState);

      return jlightState;
    }
    catch (const f3d::scene::light_exception& e)
    {
      F3DThrowJavaException(env, "app/f3d/F3D/Scene$LightException", e.what());
      return nullptr;
    }
  }

  JNIEXPORT jobject JAVA_BIND(Scene, updateLight)(
    JNIEnv* env, jobject self, jint index, jobject lightState)
  {
    if (!lightState)
    {
      return self;
    }

    const f3d::light_state_t cppLightState = JavaLightStateToCppLightState(env, lightState);
    try
    {
      GetEngine(env, self)->getScene().updateLight(index, cppLightState);
    }
    catch (const f3d::scene::light_exception& e)
    {
      F3DThrowJavaException(env, "app/f3d/F3D/Scene$LightException", e.what());
    }
    return self;
  }

  JNIEXPORT jobject JAVA_BIND(Scene, removeLight)(JNIEnv* env, jobject self, jint index)
  {
    try
    {
      GetEngine(env, self)->getScene().removeLight(index);
    }
    catch (const f3d::scene::light_exception& e)
    {
      F3DThrowJavaException(env, "app/f3d/F3D/Scene$LightException", e.what());
    }
    return self;
  }

  JNIEXPORT jobject JAVA_BIND(Scene, removeAllLights)(JNIEnv* env, jobject self)
  {
    GetEngine(env, self)->getScene().removeAllLights();
    return self;
  }

  JNIEXPORT jobject JAVA_BIND(Scene, getSceneHierarchy)(JNIEnv* env, jobject self)
  {
    const std::vector<f3d::node_state_t> cppNodeStates =
      GetEngine(env, self)->getScene().getSceneHierarchy();

    const JniLocalRef<jclass> arrayListClass(env, env->FindClass("java/util/ArrayList"));
    jmethodID arrayListConstructor = env->GetMethodID(arrayListClass, "<init>", "()V");
    jmethodID addMethod = env->GetMethodID(arrayListClass, "add", "(Ljava/lang/Object;)Z");
    jobject list = env->NewObject(arrayListClass, arrayListConstructor);

    const JniLocalRef<jclass> nodeStateClass(env, env->FindClass("app/f3d/F3D/Types$NodeState"));
    jmethodID nodeStateConstructor = env->GetMethodID(nodeStateClass, "<init>", "()V");

    jfieldID idField = env->GetFieldID(nodeStateClass, "id", "I");
    jfieldID parentIdField = env->GetFieldID(nodeStateClass, "parentId", "I");
    jfieldID levelField = env->GetFieldID(nodeStateClass, "level", "I");
    jfieldID labelField = env->GetFieldID(nodeStateClass, "label", "Ljava/lang/String;");
    jfieldID visibleField = env->GetFieldID(nodeStateClass, "visible", "Z");
    jfieldID hasChildrenField = env->GetFieldID(nodeStateClass, "hasChildren", "Z");
    jfieldID collapsedField = env->GetFieldID(nodeStateClass, "collapsed", "Z");

    for (const f3d::node_state_t& cppNodeState : cppNodeStates)
    {
      const JniLocalRef<jobject> jnodeState(
        env, env->NewObject(nodeStateClass, nodeStateConstructor));

      env->SetIntField(jnodeState, idField, cppNodeState.id);
      env->SetIntField(jnodeState, parentIdField, cppNodeState.parentId);
      env->SetIntField(jnodeState, levelField, cppNodeState.level);

      const JniLocalRef<jstring> jlabel(env, env->NewStringUTF(cppNodeState.label.c_str()));
      env->SetObjectField(jnodeState, labelField, jlabel);

      env->SetBooleanField(jnodeState, visibleField, cppNodeState.visible);
      env->SetBooleanField(jnodeState, hasChildrenField, cppNodeState.hasChildren);
      env->SetBooleanField(jnodeState, collapsedField, cppNodeState.collapsed);

      env->CallBooleanMethod(list, addMethod, jnodeState.get());
    }

    return list;
  }

  JNIEXPORT jobject JAVA_BIND(Scene, setNodeVisibility)(
    JNIEnv* env, jobject self, jint nodeId, jboolean visible)
  {
    try
    {
      GetEngine(env, self)->getScene().setNodeVisibility(nodeId, visible);
    }
    catch (const f3d::scene::node_exception& e)
    {
      F3DThrowJavaException(env, "app/f3d/F3D/Scene$NodeException", e.what());
    }
    return self;
  }

  JNIEXPORT jobject JAVA_BIND(Scene, getSceneInfo)(JNIEnv* env, jobject self)
  {
    const f3d::scene_info_t cppSceneInfo = GetEngine(env, self)->getScene().getSceneInfo();

    jclass sceneInfoClass = env->FindClass("app/f3d/F3D/Types$SceneInfo");
    jmethodID sceneInfoConstructor = env->GetMethodID(sceneInfoClass, "<init>", "()V");
    jobject jsceneInfo = env->NewObject(sceneInfoClass, sceneInfoConstructor);

    jfieldID numberOfFilesField = env->GetFieldID(sceneInfoClass, "numberOfFiles", "I");
    jfieldID numberOfActorsField = env->GetFieldID(sceneInfoClass, "numberOfActors", "I");
    jfieldID numberOfPointsField = env->GetFieldID(sceneInfoClass, "numberOfPoints", "J");
    jfieldID numberOfCellsField = env->GetFieldID(sceneInfoClass, "numberOfCells", "J");

    env->SetIntField(jsceneInfo, numberOfFilesField, cppSceneInfo.numberOfFiles);
    env->SetIntField(jsceneInfo, numberOfActorsField, cppSceneInfo.numberOfActors);
    env->SetLongField(jsceneInfo, numberOfPointsField, cppSceneInfo.numberOfPoints);
    env->SetLongField(jsceneInfo, numberOfCellsField, cppSceneInfo.numberOfCells);

    return jsceneInfo;
  }

  JNIEXPORT jobject JAVA_BIND(Scene, supports)(JNIEnv* env, jobject self, jstring filePath)
  {
    if (!filePath)
    {
      F3DThrowJavaException(env, "java/lang/IllegalArgumentException", "filePath must not be null");
      return nullptr;
    }

    const JniUTFString str(env, filePath);
    const f3d::file_availability result = GetEngine(env, self)->getScene().supports(str.c_str());

    const JniLocalRef<jclass> enumClass(env, env->FindClass("app/f3d/F3D/Scene$FileAvailability"));
    jmethodID fromValueMethod =
      env->GetStaticMethodID(enumClass, "fromValue", "(I)Lapp/f3d/F3D/Scene$FileAvailability;");
    return env->CallStaticObjectMethod(enumClass, fromValueMethod, static_cast<int>(result));
  }

  JNIEXPORT jdouble JAVA_BIND(Scene, animationTime)(JNIEnv* env, jobject self)
  {
    return GetEngine(env, self)->getScene().animationTime();
  }

  JNIEXPORT jlong JAVA_BIND(Scene, animationFrame)(JNIEnv* env, jobject self)
  {
    return static_cast<jlong>(GetEngine(env, self)->getScene().animationFrame());
  }

  JNIEXPORT jobject JAVA_BIND(Scene, supportsBuffer)(JNIEnv* env, jobject self, jbyteArray buffer)
  {
    jsize bufferLen = env->GetArrayLength(buffer);
    jbyte* bufferData = bufferLen > 0 ? env->GetByteArrayElements(buffer, nullptr) : nullptr;

    f3d::file_availability result = GetEngine(env, self)->getScene().supports(
      reinterpret_cast<std::byte*>(bufferData), static_cast<size_t>(bufferLen));

    if (bufferData)
    {
      env->ReleaseByteArrayElements(buffer, bufferData, 0);
    }

    const JniLocalRef<jclass> enumClass(env, env->FindClass("app/f3d/F3D/Scene$FileAvailability"));
    jmethodID fromValueMethod =
      env->GetStaticMethodID(enumClass, "fromValue", "(I)Lapp/f3d/F3D/Scene$FileAvailability;");
    return env->CallStaticObjectMethod(enumClass, fromValueMethod, static_cast<int>(result));
  }
}
