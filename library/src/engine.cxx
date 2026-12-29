#include "engine.h"

#include "animation_impl.h"
#include "config.h"
#include "factory.h"
#include "init.h"
#include "interactor_impl.h"
#include "log.h"
#include "scene_impl.h"
#include "statefile.h"
#include "utils.h"
#include "window_impl.h"

#include "F3DUtils.h"
#include "vtkF3DNoRenderWindow.h"

#include <vtkVersion.h>

#ifdef __EMSCRIPTEN__
#include <vtkWebAssemblyRenderWindowInteractor.h>
#endif

#include <vtksys/DynamicLoader.hxx>
#include <vtksys/SystemTools.hxx>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <fstream>
#include <istream>
#include <iterator>
#include <ostream>

namespace fs = std::filesystem;

namespace
{
//----------------------------------------------------------------------------
// Make the stored file paths relative to baseDir when contained by it, so a statefile stays
// portable alongside its files. Paths outside baseDir are kept absolute.
void RelativizeFiles(nlohmann::ordered_json& root, const fs::path& baseDir)
{
  if (!root.contains("files"))
  {
    return;
  }
  for (auto& file : root.at("files"))
  {
    const fs::path abs = fs::absolute(file.get<std::string>());
    const fs::path rel = fs::relative(abs, fs::absolute(baseDir));
    if (!rel.empty() && *rel.begin() != "..")
    {
      file = rel.generic_string();
    }
  }
}

//----------------------------------------------------------------------------
// Resolve relative file paths against baseDir so the state holds absolute paths, undoing
// RelativizeFiles.
void ResolveFiles(nlohmann::ordered_json& root, const fs::path& baseDir)
{
  if (!root.contains("files"))
  {
    return;
  }
  for (auto& file : root.at("files"))
  {
    const fs::path path = file.get<std::string>();
    if (path.is_relative())
    {
      file = (baseDir / path).lexically_normal().generic_string();
    }
  }
}
}

namespace f3d
{
class engine::internals
{
public:
  template<typename F>
  static bool BackendAvailable(F&& func)
  {
    try
    {
      return func() != nullptr;
    }
    catch (const context::loading_exception&)
    {
      return false;
    }
  }

  std::unique_ptr<options> Options;
  std::unique_ptr<detail::window_impl> Window;
  std::unique_ptr<detail::scene_impl> Scene;
  std::unique_ptr<detail::interactor_impl> Interactor;
};

//----------------------------------------------------------------------------
engine::engine(const std::optional<window::Type>& windowType, bool offscreen,
  const context::function& loader, std::string_view id)
  : Internals(new engine::internals)
{
  // Ensure all lib initialization is done (once)
  detail::init::initialize();

  // Recover cache directory
  fs::path cachePath;
#if defined(_WIN32)
  std::optional<std::string> appData = utils::getKnownFolder(utils::KnownFolder::LOCALAPPDATA);
  if (appData.has_value() && !appData.value().empty())
  {
    cachePath = fs::path(appData.value());
  }
#else

#if defined(__unix__)
  // Implementing XDG specifications
  std::optional<std::string> xdgCacheHome = utils::getEnv("XDG_CACHE_HOME");
  if (xdgCacheHome.has_value() && !xdgCacheHome.value().empty())
  {
    cachePath = fs::path(xdgCacheHome.value());
  }
  else
#endif
  {
    std::optional<std::string> home = utils::getEnv("HOME");
    if (home.has_value() && !home.value().empty())
    {
      cachePath = fs::path(home.value());
#if defined(__APPLE__)
      cachePath = cachePath / "Library" / "Caches";
#elif defined(__unix__)
      cachePath /= ".cache";
#endif
    }
  }
#endif

  this->Internals->Options = std::make_unique<options>();

  try
  {
    this->Internals->Window = std::make_unique<detail::window_impl>(
      *this->Internals->Options, windowType, offscreen, loader, id);
  }
  catch (const engine::no_window_exception& ex)
  {
    delete this->Internals;
    throw ex;
  }

  if (!cachePath.empty())
  {
    cachePath /= "f3d";
    this->Internals->Window->SetCachePath(cachePath);
  }

  this->Internals->Scene =
    std::make_unique<detail::scene_impl>(*this->Internals->Options, *this->Internals->Window);

  // Do not create an interactor for NONE
  if (windowType != window::Type::NONE)
  {
    this->Internals->Interactor =
      std::make_unique<detail::interactor_impl>(*this->Internals->Options, *this->Internals->Window,
        *this->Internals->Scene, this->Internals->Scene->GetAnimationImpl());
  }

#ifdef __EMSCRIPTEN__
  // Set canvas selector for wasm window
  if (windowType == window::Type::WASM)
  {
    vtkRenderWindowInteractor* interactor =
      this->Internals->Window->GetRenderWindow()->GetInteractor();
    vtkWebAssemblyRenderWindowInteractor* wasmInteractor =
      vtkWebAssemblyRenderWindowInteractor::SafeDownCast(interactor);
    wasmInteractor->SetCanvasSelector(id.empty() ? "#canvas" : id.data());
  }
#endif
}

//----------------------------------------------------------------------------
engine engine::create(bool offscreen)
{
  return { std::nullopt, offscreen, nullptr };
}

//----------------------------------------------------------------------------
engine engine::createNone()
{
  return { window::Type::NONE, true, nullptr };
}

//----------------------------------------------------------------------------
engine engine::createGLX(bool offscreen)
{
  return { window::Type::GLX, offscreen, context::glx() };
}

//----------------------------------------------------------------------------
engine engine::createWGL(bool offscreen)
{
  return { window::Type::WGL, offscreen, context::wgl() };
}

//----------------------------------------------------------------------------
engine engine::createCOCOA(bool offscreen)
{
  return { window::Type::COCOA, offscreen, context::cocoa() };
}

//----------------------------------------------------------------------------
engine engine::createEGL()
{
  return { window::Type::EGL, true, context::egl() };
}

//----------------------------------------------------------------------------
engine engine::createOSMesa()
{
  return { window::Type::OSMESA, true, context::osmesa() };
}

//----------------------------------------------------------------------------
engine engine::createXR()
{
  return { window::Type::XR, false, nullptr };
}

//----------------------------------------------------------------------------
engine engine::createExternal([[maybe_unused]] const context::function& getProcAddress)
{
  if (getProcAddress == nullptr)
  {
    throw engine::no_window_exception(
      "Cannot create an external window without a context function");
  }
  return { window::Type::EXTERNAL, false, getProcAddress };
}

//----------------------------------------------------------------------------
engine engine::createExternalGLX()
{
  return { window::Type::EXTERNAL, false, context::glx() };
}

//----------------------------------------------------------------------------
engine engine::createExternalWGL()
{
  return { window::Type::EXTERNAL, false, context::wgl() };
}

//----------------------------------------------------------------------------
engine engine::createExternalCOCOA()
{
  return { window::Type::EXTERNAL, false, context::cocoa() };
}

//----------------------------------------------------------------------------
engine engine::createExternalEGL()
{
  return { window::Type::EXTERNAL, false, context::egl() };
}

//----------------------------------------------------------------------------
engine engine::createExternalOSMesa()
{
  return { window::Type::EXTERNAL, false, context::osmesa() };
}

//----------------------------------------------------------------------------
engine engine::createWasm(std::string_view canvasSelector)
{
#ifndef __EMSCRIPTEN__
  throw engine::no_window_exception("Cannot create a WebAssembly window on this platform");
#endif
  return { window::Type::WASM, false, nullptr, canvasSelector };
}

//----------------------------------------------------------------------------
engine::~engine()
{
  delete this->Internals;
}

//----------------------------------------------------------------------------
engine::engine(engine&& other) noexcept
{
  this->Internals = other.Internals;
  other.Internals = nullptr;
}

//----------------------------------------------------------------------------
engine& engine::operator=(engine&& other) noexcept
{
  delete this->Internals;
  this->Internals = other.Internals;
  other.Internals = nullptr;
  return *this;
}

//----------------------------------------------------------------------------
engine& engine::setOptions(const options& opt)
{
  *this->Internals->Options = opt;
  return *this;
}

//----------------------------------------------------------------------------
engine& engine::setOptions(options&& opt)
{
  *this->Internals->Options = std::move(opt);
  return *this;
}

//----------------------------------------------------------------------------
options& engine::getOptions()
{
  return *this->Internals->Options;
}

//----------------------------------------------------------------------------
window& engine::getWindow()
{
  if (this->Internals->Window->getType() == window::Type::NONE)
  {
    throw engine::no_window_exception("No window with this engine");
  }
  return *this->Internals->Window;
}

//----------------------------------------------------------------------------
scene& engine::getScene()
{
  return *this->Internals->Scene;
}

//----------------------------------------------------------------------------
interactor& engine::getInteractor()
{
  if (!this->Internals->Interactor)
  {
    throw engine::no_interactor_exception("No interactor with this engine");
  }
  return *this->Internals->Interactor;
}

//----------------------------------------------------------------------------
engine::state engine::dump()
{
  engine::state st;
  st.Content = detail::captureStateContent(
    *this->Internals->Scene, *this->Internals->Window, *this->Internals->Options);
  return st;
}

//----------------------------------------------------------------------------
engine& engine::load(const engine::state& st)
{
  detail::restoreStateContent(
    *this->Internals->Scene, *this->Internals->Window, *this->Internals->Options, st.Content);
  return *this;
}

//----------------------------------------------------------------------------
engine::state engine::state::fromString(const std::string& content)
{
  engine::state st;
  try
  {
    st.Content = nlohmann::ordered_json::parse(content).dump(2);
  }
  catch (const nlohmann::json::exception& ex)
  {
    throw engine::statefile_exception(std::string("Could not parse state content: ") + ex.what());
  }
  return st;
}

//----------------------------------------------------------------------------
engine::state engine::state::fromFile(const fs::path& filePath)
{
  engine::state st;
  try
  {
    std::ifstream stream(filePath);
    if (!stream.is_open())
    {
      throw engine::statefile_exception(
        "Could not open statefile for reading: " + filePath.string());
    }
    nlohmann::ordered_json root = nlohmann::ordered_json::parse(stream);
    // parent_path is lexical and cannot throw a filesystem_error here
    ::ResolveFiles(root, filePath.parent_path());
    st.Content = root.dump(2);
  }
  catch (const nlohmann::json::exception& ex)
  {
    throw engine::statefile_exception(
      "Could not parse statefile " + filePath.string() + ": " + ex.what());
  }
  return st;
}

//----------------------------------------------------------------------------
engine::state engine::state::fromClipboard()
{
#if F3D_MODULE_CLIP
  std::string content;
  if (!F3DUtils::GetFromClipboard(content))
  {
    // LCOV_EXCL_START Cannot test clipboard failure in the CI
    throw engine::statefile_exception("Could not read a state from the clipboard");
    // LCOV_EXCL_STOP
  }
  return engine::state::fromString(content);
#else
  throw engine::statefile_exception(
    "Clipboard support is not available in this build, cannot read a state from the clipboard");
#endif
}

//----------------------------------------------------------------------------
std::string engine::state::toString() const
{
  return this->Content;
}

//----------------------------------------------------------------------------
void engine::state::toFile(const fs::path& filePath) const
{
  try
  {
    std::ofstream stream(filePath);
    if (!stream.is_open())
    {
      throw engine::statefile_exception(
        "Could not open statefile for writing: " + filePath.string());
    }
    nlohmann::ordered_json root = nlohmann::ordered_json::parse(this->Content);
    ::RelativizeFiles(root, filePath.parent_path());
    stream << root.dump(2) << '\n';
  }
  catch (const fs::filesystem_error& ex)
  {
    throw engine::statefile_exception(
      "Could not save statefile " + filePath.string() + ": " + ex.what());
  }
}

//----------------------------------------------------------------------------
void engine::state::toClipboard() const
{
#if F3D_MODULE_CLIP
  if (!F3DUtils::CopyToClipboard(this->Content))
  {
    // LCOV_EXCL_START Cannot test clipboard failure in the CI
    throw engine::statefile_exception("Could not copy the state to the clipboard");
    // LCOV_EXCL_STOP
  }

#else
  throw engine::statefile_exception(
    "Clipboard support is not available in this build, cannot copy the state to the clipboard");
#endif
}

//----------------------------------------------------------------------------
std::ostream& operator<<(std::ostream& stream, const engine::state& st)
{
  stream << st.Content;
  return stream;
}

//----------------------------------------------------------------------------
std::istream& operator>>(std::istream& stream, engine::state& st)
{
  const std::string content{ std::istreambuf_iterator<char>(stream),
    std::istreambuf_iterator<char>() };
  st = engine::state::fromString(content);
  return stream;
}

//----------------------------------------------------------------------------
std::map<std::string, bool> engine::getRenderingBackendList()
{
  std::map<std::string, bool> backends;

  backends["glx"] = engine::internals::BackendAvailable(context::glx);
  backends["wgl"] = engine::internals::BackendAvailable(context::wgl);
  backends["cocoa"] = engine::internals::BackendAvailable(context::cocoa);
  backends["egl"] = engine::internals::BackendAvailable(context::egl);
  backends["osmesa"] = engine::internals::BackendAvailable(context::osmesa);
  backends["xr"] = engine::internals::BackendAvailable(context::xr);

  return backends;
}

//----------------------------------------------------------------------------
void engine::loadPlugin(const std::string& pathOrName, const std::vector<fs::path>& searchPaths)
{
  if (pathOrName.empty())
  {
    return;
  }

  std::string pluginOrigin = "static";
  factory* factory = factory::instance();

  // check if the plugin is already loaded
  auto plugs = factory->getPlugins();
  if (std::ranges::any_of(plugs, [pathOrName](const plugin* plug)
        { return (plug->getName() == pathOrName || plug->getOrigin() == pathOrName); }))
  {
    log::debug("Plugin \"", pathOrName, "\" already loaded");
    return;
  }

  // check if the plugin is a known static plugin
  factory::plugin_initializer_t init_plugin = factory->getStaticInitializer(pathOrName);

  if (init_plugin == nullptr)
  {
    vtksys::DynamicLoader::LibraryHandle handle = nullptr;
    try
    {
      const fs::path fullPath = utils::collapsePath(pathOrName);
      if (fs::exists(fullPath))
      {
        // plugin provided as full path
        log::debug("Trying to load plugin from: \"", fullPath, "\"");
        handle = vtksys::DynamicLoader::OpenLibrary(fullPath.string());

        if (!handle)
        {
          throw engine::plugin_exception("Cannot open the library \"" + fullPath.string() +
            "\": " + vtksys::DynamicLoader::LastError());
        }
        else
        {
          pluginOrigin = fullPath.string();
        }
      }
      else
      {
        // Not a full path
        // Construct the library file name from the plugin name
        std::string libName = vtksys::DynamicLoader::LibPrefix();
        libName += "f3d-plugin-";
        libName += pathOrName;
        libName += vtksys::DynamicLoader::LibExtension();

        // try search paths
        for (fs::path tryPath : searchPaths)
        {
          tryPath /= libName;
          if (fs::exists(tryPath))
          {
            log::debug(
              "Trying to load \"", pathOrName, "\" plugin from: \"", tryPath.string(), "\"");
            handle = vtksys::DynamicLoader::OpenLibrary(tryPath.string());

            if (handle)
            {
              // plugin is found and loaded
              pluginOrigin = tryPath.string();
              break;
            }
            else
            {
              log::debug("Could not load \"", tryPath.string(),
                "\" because: ", vtksys::DynamicLoader::LastError());
            }
          }
        }
        if (!handle)
        {
          // Rely on internal system (e.g. LD_LIBRARY_PATH on Linux) by giving only the file name
          log::debug("Trying to load plugin relying on internal system: ", libName);
          handle = vtksys::DynamicLoader::OpenLibrary(libName);
          if (!handle)
          {
            throw engine::plugin_exception("Cannot open the library \"" + pathOrName +
              "\": " + vtksys::DynamicLoader::LastError());
          }
          else
          {
            pluginOrigin = "system";
          }
        }
      }
    }
    catch (const fs::filesystem_error& ex)
    {
      throw engine::plugin_exception(std::string("Could not load plugin: ") + ex.what());
    }

    init_plugin = reinterpret_cast<factory::plugin_initializer_t>(
      vtksys::DynamicLoader::GetSymbolAddress(handle, "init_plugin"));
    if (init_plugin == nullptr)
    {
      throw engine::plugin_exception("Cannot find init_plugin symbol in library \"" + pathOrName +
        "\": " + vtksys::DynamicLoader::LastError());
    }
  }

  plugin* plug = init_plugin();
  plug->setOrigin(pluginOrigin);
  factory->load(plug);
  log::debug("Loaded plugin ", plug->getName(), " from: \"", plug->getOrigin(), "\"");
}

//----------------------------------------------------------------------------
void engine::autoloadPlugins()
{
  factory::instance()->autoload();
}

//----------------------------------------------------------------------------
std::vector<std::string> engine::getPluginsList(const fs::path& pluginPath)
{
  constexpr std::string_view ext = ".json";
  std::vector<std::string> pluginNames;
  try
  {
    for (auto& entry : fs::directory_iterator(pluginPath))
    {
      const fs::path& fullPath = entry.path();
      if (fullPath.extension() == ext)
      {
        try
        {
          auto root = nlohmann::json::parse(std::ifstream(fullPath));

          auto name = root.find("name");

          if (name != root.end() && name.value().is_string())
          {
            pluginNames.push_back(name.value().get<std::string>());
          }
        }
        catch (const nlohmann::json::parse_error& ex)
        {
          log::warn(fullPath, " is not a valid JSON file: ", ex.what());
        }
      }
    }
  }
  catch (const fs::filesystem_error&)
  {
  }

  return pluginNames;
}

//----------------------------------------------------------------------------
std::vector<std::string> engine::getAllReaderOptionNames()
{
  return factory::instance()->getAllReaderOptionNames();
}

//----------------------------------------------------------------------------
void engine::setReaderOption(const std::string& name, const std::string& value)
{
  if (!factory::instance()->setReaderOption(name, value))
  {
    throw options::inexistent_exception("Reader option " + name + " does not exist");
  }
}

//----------------------------------------------------------------------------
engine::libInformation engine::getLibInfo()
{
  libInformation libInfo;
  libInfo.Version = detail::LibVersion;
  libInfo.VersionFull = detail::LibVersionFull;
  libInfo.BuildDate = detail::LibBuildDate;
  libInfo.BuildSystem = detail::LibBuildSystem;
  libInfo.Compiler = detail::LibCompiler;

#if F3D_MODULE_ANARI
  libInfo.Modules["ANARI"] = true;
#else
  libInfo.Modules["ANARI"] = false;
#endif

#if F3D_MODULE_CLIP
  libInfo.Modules["Clip"] = true;
#else
  libInfo.Modules["Clip"] = false;
#endif

#if F3D_MODULE_DMON
  libInfo.Modules["DMON"] = true;
#else
  libInfo.Modules["DMON"] = false;
#endif

#if F3D_MODULE_EXR
  libInfo.Modules["OpenEXR"] = true;
#else
  libInfo.Modules["OpenEXR"] = false;
#endif

#if F3D_MODULE_FFMPEG
  libInfo.Modules["FFmpeg"] = true;
#else
  libInfo.Modules["FFmpeg"] = false;
#endif

#if F3D_MODULE_MESHOPT
  libInfo.Modules["MeshOptimizer"] = true;
#else
  libInfo.Modules["MeshOptimizer"] = false;
#endif

#if F3D_MODULE_OPENXR
  libInfo.Modules["OpenXR"] = true;
#else
  libInfo.Modules["OpenXR"] = false;
#endif

#if F3D_MODULE_RAYTRACING
  libInfo.Modules["Raytracing"] = true;
#else
  libInfo.Modules["Raytracing"] = false;
#endif

#if F3D_MODULE_TINYFILEDIALOGS
  libInfo.Modules["TinyFileDialogs"] = true;
#else
  libInfo.Modules["TinyFileDialogs"] = false;
#endif

#if F3D_MODULE_UI
  libInfo.Modules["ImGui"] = true;
#else
  libInfo.Modules["ImGui"] = false;
#endif

#if F3D_MODULE_WEBP
  libInfo.Modules["WebP"] = true;
#else
  libInfo.Modules["WebP"] = false;
#endif

  const std::string vtkVersion = std::string(vtkVersion::GetVTKVersionFull());
  if (!vtkVersion.empty())
  {
    libInfo.VTKVersion = vtkVersion;
    const std::string date = std::to_string(vtkVersion::GetVTKBuildVersion());
    if (date.size() == 8)
    {
      libInfo.VTKVersion += std::string(" (date: ") + date + ")";
    }
  }
  else
  {
    libInfo.VTKVersion = vtkVersion::GetVTKVersion();
  }

  libInfo.Copyrights.emplace_back("2019-2021 Kitware SAS");
  libInfo.Copyrights.emplace_back("2021-2025 Michael Migliore, Mathieu Westphal");
  libInfo.Copyrights.emplace_back("2025-2026 F3D-APP Foundation");
  libInfo.License = "BSD-3-Clause";

  return libInfo;
}

//----------------------------------------------------------------------------
std::vector<engine::readerInformation> engine::getReadersInfo()
{
  std::vector<readerInformation> readersInfo;
  const auto& plugins = factory::instance()->getPlugins();
  for (const auto* plugin : plugins)
  {
    for (const auto& reader : plugin->getReaders())
    {
      readerInformation info;
      info.PluginName = plugin->getName();
      info.Name = reader->getName();
      info.Description = reader->getLongDescription();
      info.Extensions = reader->getExtensions();
      info.MimeTypes = reader->getMimeTypes();
      info.HasSceneReader = reader->hasSceneReader();
      info.HasGeometryReader = reader->hasGeometryReader();
      info.SupportsStream = reader->supportsStream();
      readersInfo.push_back(info);
    }
  }
  return readersInfo;
}

//----------------------------------------------------------------------------
engine& engine::setCachePath(const fs::path& cachePath)
{
  this->Internals->Window->SetCachePath(cachePath);
  return *this;
}

//----------------------------------------------------------------------------
fs::path engine::getCachePath() const
{
  return this->Internals->Window->GetCachePath();
}

//----------------------------------------------------------------------------
engine& engine::setResourcesPath(const fs::path& resourcesPath)
{
  this->Internals->Window->SetResourcesPath(resourcesPath);
  return *this;
}

//----------------------------------------------------------------------------
fs::path engine::getResourcesPath() const
{
  return this->Internals->Window->GetResourcesPath();
}

//----------------------------------------------------------------------------
engine::no_window_exception::no_window_exception(const std::string& what)
  : exception(what)
{
}

//----------------------------------------------------------------------------
engine::no_interactor_exception::no_interactor_exception(const std::string& what)
  : exception(what)
{
}

//----------------------------------------------------------------------------
engine::plugin_exception::plugin_exception(const std::string& what)
  : exception(what)
{
}

//----------------------------------------------------------------------------
engine::cache_exception::cache_exception(const std::string& what)
  : exception(what)
{
}

//----------------------------------------------------------------------------
engine::statefile_exception::statefile_exception(const std::string& what)
  : exception(what)
{
}

//----------------------------------------------------------------------------
engine::resource_exception::resource_exception(const std::string& what)
  : exception(what)
{
}

}
