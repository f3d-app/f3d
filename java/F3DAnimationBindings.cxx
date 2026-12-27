#include "F3DJavaBindings.h"

#include <app_f3d_F3D_Animation.h>

#include <animation.h>
#include <types.h>

#include "macros.h"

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

static f3d::animation::Direction JavaDirectionToNative(JNIEnv* env, jobject direction)
{
  const JniLocalRef<jclass> directionEnum(env, env->GetObjectClass(direction));
  jmethodID ordinalMethod = env->GetMethodID(directionEnum, "ordinal", "()I");
  const jint ordinal = env->CallIntMethod(direction, ordinalMethod);

  switch (ordinal)
  {
    case 0:
      return f3d::animation::Direction::FORWARD;
    default:
      return f3d::animation::Direction::BACKWARD;
  }
}

extern "C"
{
  JNIEXPORT jobject JAVA_BIND(Animation, loadTime)(JNIEnv* env, jobject self, jdouble timeValue)
  {
    GetEngine(env, self)->getScene().getAnimation().loadTime(timeValue);
    return self;
  }

  JNIEXPORT jdoubleArray JAVA_BIND(Animation, getTimeRange)(JNIEnv* env, jobject self)
  {
    auto [minTime, maxTime] = GetEngine(env, self)->getScene().getAnimation().getTimeRange();

    jdoubleArray result = env->NewDoubleArray(2);
    jdouble timeRange[] = { minTime, maxTime };
    env->SetDoubleArrayRegion(result, 0, 2, timeRange);

    return result;
  }

  JNIEXPORT jdoubleArray JAVA_BIND(Animation, getKeyFrames)(JNIEnv* env, jobject self)
  {
    auto keyFrameVec = GetEngine(env, self)->getScene().getAnimation().getKeyFrames();
    jdoubleArray result = env->NewDoubleArray(keyFrameVec.size());
    const jdouble* keyFrames = keyFrameVec.data();
    env->SetDoubleArrayRegion(result, 0, keyFrameVec.size(), keyFrames);
    return result;
  }

  JNIEXPORT jint JAVA_BIND(Animation, count)(JNIEnv* env, jobject self)
  {
    return GetEngine(env, self)->getScene().getAnimation().count();
  }

  JNIEXPORT jstring JAVA_BIND(Animation, getCurrentName)(JNIEnv* env, jobject self)
  {
    return env->NewStringUTF(GetEngine(env, self)->getScene().getAnimation().getName().c_str());
  }

  JNIEXPORT jstring JAVA_BIND(Animation, getName)(JNIEnv* env, jobject self, jint index)
  {
    return env->NewStringUTF(
      GetEngine(env, self)->getScene().getAnimation().getName(index).c_str());
  }

  JNIEXPORT jobject JAVA_BIND(Animation, getNames)(JNIEnv* env, jobject self)
  {
    return CreateStringList(env, GetEngine(env, self)->getScene().getAnimation().getNames());
  }

  JNIEXPORT jobject JAVA_BIND_OVERLOAD(Animation, toggle, )(JNIEnv* env, jobject self)
  {
    GetEngine(env, self)->getScene().getAnimation().toggle();
    return self;
  }

  JNIEXPORT jobject JAVA_BIND_OVERLOAD(Animation, start, )(JNIEnv* env, jobject self)
  {
    GetEngine(env, self)->getScene().getAnimation().start();
    return self;
  }

  JNIEXPORT jobject JAVA_BIND(Animation, stop)(JNIEnv* env, jobject self)
  {
    GetEngine(env, self)->getScene().getAnimation().stop();
    return self;
  }

  JNIEXPORT jobject JAVA_BIND(Animation, reset)(JNIEnv* env, jobject self)
  {
    GetEngine(env, self)->getScene().getAnimation().reset();
    return self;
  }

  JNIEXPORT jboolean JAVA_BIND(Animation, isPlaying)(JNIEnv* env, jobject self)
  {
    return GetEngine(env, self)->getScene().getAnimation().isPlaying();
  }

  JNIEXPORT jdouble JAVA_BIND(Animation, getDeltaTime)(JNIEnv* env, jobject self)
  {
    return GetEngine(env, self)->getScene().getAnimation().getDeltaTime();
  }

  JNIEXPORT jobject JAVA_BIND(Animation, setDeltaTime)(JNIEnv* env, jobject self, jdouble deltaTime)
  {
    GetEngine(env, self)->getScene().getAnimation().setDeltaTime(deltaTime);
    return self;
  }

  JNIEXPORT jdouble JAVA_BIND(Animation, getCurrentTime)(JNIEnv* env, jobject self)
  {
    std::optional<double> time = GetEngine(env, self)->getScene().getAnimation().getCurrentTime();
    return time.has_value() ? time.value() : 0.0;
  }

  JNIEXPORT jobject JAVA_BIND(Animation, tick)(JNIEnv* env, jobject self)
  {
    GetEngine(env, self)->getScene().getAnimation().tick();
    return self;
  }

  // Hide deprecation warnings
  F3D_SILENT_WARNING_PUSH()
  F3D_SILENT_WARNING_DECL(4996, "deprecated-declarations")

  JNIEXPORT jobject JAVA_BIND_OVERLOAD(Animation, toggle, Lapp_f3d_F3D_Animation_00024Direction_2)(
    JNIEnv* env, jobject self, jobject direction)
  {
    const f3d::animation::Direction nativeDirection = JavaDirectionToNative(env, direction);
    GetEngine(env, self)->getScene().getAnimation().toggle(nativeDirection);
    return self;
  }

  JNIEXPORT jobject JAVA_BIND_OVERLOAD(Animation, start, Lapp_f3d_F3D_Animation_00024Direction_2)(
    JNIEnv* env, jobject self, jobject direction)
  {
    const f3d::animation::Direction nativeDirection = JavaDirectionToNative(env, direction);
    GetEngine(env, self)->getScene().getAnimation().start(nativeDirection);
    return self;
  }

  JNIEXPORT jobject JAVA_BIND(Animation, getDirection)(JNIEnv* env, jobject self)
  {
    const f3d::animation::Direction nativeDirection =
      GetEngine(env, self)->getScene().getAnimation().getDirection();

    const JniLocalRef<jclass> enumClass(env, env->FindClass("app/f3d/F3D/Animation$Direction"));
    jfieldID fieldID;

    switch (nativeDirection)
    {
      case f3d::animation::Direction::FORWARD:
        fieldID = env->GetStaticFieldID(enumClass, "FORWARD", "Lapp/f3d/F3D/Animation$Direction;");
        break;
      default:
        fieldID = env->GetStaticFieldID(enumClass, "BACKWARD", "Lapp/f3d/F3D/Animation$Direction;");
        break;
    }

    return env->GetStaticObjectField(enumClass, fieldID);
  }

  // Pop back deprecation warnings
  F3D_SILENT_WARNING_POP()
}
