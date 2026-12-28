#include "F3DStarter.h"

#include "F3DConfig.h"
#include "F3DConfigFileTools.h"
#include "F3DException.h"
#include "F3DIcon.h"
#include "F3DNSDelegate.h"
#include "F3DOptionsTools.h"
#include "F3DPluginsTools.h"
#include "F3DResourcesTools.h"
#include "F3DSystemTools.h"

#if F3D_MODULE_DMON
#define DMON_IMPL
#ifdef WIN32
#pragma warning(push)
#pragma warning(disable : 4505)
#include "dmon.h"
// dmon includes Windows.h which defines 'ERROR' and conflicts with log.h
#undef ERROR
#pragma warning(pop)
#elif __APPLE__
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#include "dmon.h"
#pragma clang diagnostic pop
#else
#include "dmon.h"
#endif
#endif

#if F3D_MODULE_TINYFILEDIALOGS
#include "tinyfiledialogs.h"
#endif

#include "engine.h"
#include "interactor.h"
#include "log.h"
#include "options.h"
#include "utils.h"
#include "video_encoder.h"
#include "window.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <atomic>
#include <cassert>
#include <cmath>
#include <csignal>
#include <filesystem>
#include <format>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <mutex>
#include <numeric>
#include <optional>
#include <regex>
#include <set>
#include <sstream>
#include <thread>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <stdio.h>
#define SET_STDIN_BINARY_MODE() _setmode(_fileno(stdin), O_BINARY)
#else
#define SET_STDIN_BINARY_MODE() ((void)0)
#endif

namespace fs = std::filesystem;

// This pointer is used to retrieve the interactor in case an OS signal is handled
f3d::interactor* GlobalInteractor = nullptr;

constexpr std::string_view F3D_PIPED = "-";

namespace
{
// helper to apply Callable to all items of OptionValue no matter if it is a
// single valued string or a vector of strings
// based on example at https://en.cppreference.com/cpp/utility/variant/visit2

template<typename Callable>
void apply_to_all(F3DOptionsTools::OptionValue& option, Callable f)
{
  std::visit(
    [f](auto&& value)
    {
      using T = std::decay_t<decltype(value)>;
      if constexpr (std::is_same_v<T, std::string>)
      {
        f(value);
      }
      else if constexpr (std::is_same_v<T, std::vector<std::string>>)
      {
        for (auto& item : value)
        {
          f(item);
        }
      }
      else
      {
        static_assert(false, "non-exhaustive visitor!");
      }
    },
    option);
}
std::string HandleDefine(
  f3d::options& libOptions, std::string& keyForLog, const std::string& optionValue, bool quiet)
{
  keyForLog = optionValue;
  const std::string::size_type sepidx = optionValue.find_first_of('=');
  if (sepidx == std::string::npos && !quiet)
  {
    f3d::log::warn("Could not parse a define '", optionValue, "'");
    return optionValue;
  }
  const auto key = optionValue.substr(0, sepidx);
  const auto value = optionValue.substr(sepidx + 1);
  // Handle reader options
  std::vector<std::string> readerOptionNames = f3d::engine::getAllReaderOptionNames();
  if (std::ranges::find(readerOptionNames, key) != readerOptionNames.end())
  {
    f3d::engine::setReaderOption(key, value);
  }
  else
  {
    libOptions.setAsString(key, value);
  }
  keyForLog = key;
  return value;
}

void HandleReset(f3d::options& libOptions, std::string& keyForLog, const std::string& optionValue)
{
  keyForLog = optionValue;
  if (optionValue.empty())
  {
    f3d::log::warn("Invalid option: 'reset' must be followed by a valid "
                   "option name, ignoring entry");
    return;
  }
  libOptions.reset(optionValue);
}
}

class F3DStarter::F3DInternals
{
public:
  F3DInternals() = default;

  using log_entry_t =
    std::tuple<std::string, std::string, std::string, std::string, F3DOptionsTools::OptionValue>;

  // XXX: The values in the following two structs
  // are left uninitialized as the will all be initialized from
  // F3DOptionsTools::DefaultAppOptions
  struct CameraConfiguration
  {
    std::vector<double> CameraPosition;
    std::vector<double> CameraFocalPoint;
    std::optional<f3d::direction_t> CameraViewUp;
    double CameraViewAngle;
    std::optional<f3d::direction_t> CameraDirection;
    double CameraZoomFactor;
    double CameraAzimuthAngle;
    double CameraElevationAngle;
  };

  struct F3DAppOptions
  {
    std::string Output;
    std::string OutputVideo;
    std::string VideoEncoder;
    double VideoBitrate;
    bool VideoLowLatency;
    std::string LoadStatefile;
    std::string SaveStatefile;
    std::string StatefileFilename;
    bool BindingsList;
    bool NoBackground;
    bool NoRender;
    bool NoCache;
    bool OffScreen;
    std::string RenderingBackend;
    std::optional<double> MaxSize;
    std::optional<double> AnimationTime;
    bool Watch;
    double FrameRate;
    std::vector<std::string> Plugins;
    std::string PluginsPath;
    std::string ScreenshotFilename;
    std::string VerboseLevel;
    std::string MultiFileMode;
    std::string MultiFileRegex;
    bool RecursiveDirAdd;
    bool RemoveEmptyFileGroups;
    std::vector<int> Resolution;
    std::vector<int> Position;
    std::string ColorMapFile;
    std::string FinalShaderFile;
    std::string OpacityMapFile;
    CameraConfiguration CamConf;
    std::string Reference;
    double RefThreshold;
    std::string InteractionTestRecordFile;
    std::string InteractionTestPlayFile;
    std::string CommandScriptFile;
    std::string AntiAliasing;
    std::string PointSprites;
    std::string Blending;
  };

  void SetupCamera(const CameraConfiguration& camConf)
  {
    f3d::camera& cam = this->Engine->getWindow().getCamera();

    // Handle direction first as it needs reset for proper positions
    if (camConf.CameraPosition.size() != 3 && camConf.CameraDirection.has_value())
    {
      f3d::vector3_t dir = camConf.CameraDirection.value();
      f3d::point3_t foc;
      f3d::point3_t pos;
      cam.getFocalPoint(foc);
      for (int i = 0; i < 3; i++)
      {
        pos[i] = foc[i] - dir[i];
      }
      cam.setPosition(pos);
    }

    // Reset position using bounds
    const double defaultZoom = this->LibOptions.interactor.style == "2d" ? 1.0 : 0.9;
    cam.resetToBounds(camConf.CameraZoomFactor > 0 ? camConf.CameraZoomFactor : defaultZoom);

    // Take hard coded camera parameters into account
    if (camConf.CameraPosition.size() == 3)
    {
      f3d::point3_t pos;
      std::copy_n(camConf.CameraPosition.begin(), 3, pos.begin());
      cam.setPosition(pos);
    }
    if (camConf.CameraFocalPoint.size() == 3)
    {
      f3d::point3_t foc;
      std::copy_n(camConf.CameraFocalPoint.begin(), 3, foc.begin());
      cam.setFocalPoint(foc);
    }
    if (camConf.CameraViewUp.has_value())
    {
      cam.setViewUp(camConf.CameraViewUp.value());
    }
    if (camConf.CameraViewAngle > 0)
    {
      cam.setViewAngle(camConf.CameraViewAngle);
    }

    cam.azimuth(camConf.CameraAzimuthAngle).elevation(camConf.CameraElevationAngle);
    cam.setCurrentAsDefault();
  }

  /**
   * Drop the camera options carried by a loaded statefile from the persistent statefile options
   * layer. The statefile camera is a one-shot restore hint: it must only apply to the initial group
   * load so that switching file groups reframes normally afterwards, instead of keeping the
   * restored camera pinned like a `--camera-position` command line option.
   */
  void ConsumeStatefileCameraOptions()
  {
    for (F3DOptionsTools::OptionsEntries* entries :
      { &this->StatefileOptionsEntries, &this->RuntimeStatefileOptionsEntries })
    {
      for (F3DOptionsTools::OptionsEntry& entry : *entries)
      {
        F3DOptionsTools::OptionsDict& dict = std::get<0>(entry);
        for (const char* key :
          { "camera-position", "camera-focal-point", "camera-view-up", "camera-view-angle" })
        {
          dict.erase(key);
        }
      }
    }
  }

  static bool ParseStatefile(const fs::path& statefilePath,
    F3DOptionsTools::OptionsDict& outOptions, std::vector<std::string>& outFiles,
    std::optional<F3DStarter::StatefileFileGroups>& outFileGroups,
    std::optional<std::pair<int, int>>& outWindowSize,
    std::optional<std::pair<int, int>>& outWindowPosition)
  {
    std::ifstream stream(statefilePath);
    if (!stream.is_open())
    {
      f3d::log::warn("Could not open statefile, skipping: ", statefilePath.string());
      return false;
    }
    return F3DInternals::ParseStatefileContent(stream, statefilePath.parent_path(), outOptions,
      outFiles, outFileGroups, outWindowSize, outWindowPosition);
  }

  static bool ParseStatefileContent(std::istream& stream, const fs::path& baseDir,
    F3DOptionsTools::OptionsDict& outOptions, std::vector<std::string>& outFiles,
    std::optional<F3DStarter::StatefileFileGroups>& outFileGroups,
    std::optional<std::pair<int, int>>& outWindowSize,
    std::optional<std::pair<int, int>>& outWindowPosition)
  {
    /* Resolve a path stored in a statefile against the statefile directory (baseDir), mirroring how
     * the file paths were stored */
    const auto resolvePath = [&baseDir](const std::string& stored)
    {
      fs::path path = stored;
      if (path.is_relative() && !baseDir.empty())
      {
        path = (baseDir / path).lexically_normal();
      }
      return fs::absolute(path);
    };

    try
    {
      const nlohmann::ordered_json root = nlohmann::ordered_json::parse(stream);

      if (root.contains("files"))
      {
        for (const auto& file : root.at("files"))
        {
          outFiles.emplace_back(resolvePath(file.get<std::string>()).string());
        }
      }

      // Optional app-specific file groups (including the ones not currently loaded), added by
      // AugmentStatefileContent. Absent from statefiles produced by libf3d alone.
      if (root.contains("file_groups"))
      {
        const nlohmann::ordered_json& fileGroups = root.at("file_groups");
        F3DStarter::StatefileFileGroups groups;
        groups.Current = fileGroups.at("current").get<int>();
        for (const auto& group : fileGroups.at("groups"))
        {
          std::vector<fs::path> paths;
          for (const auto& file : group.at("files"))
          {
            paths.emplace_back(resolvePath(file.get<std::string>()));
          }
          groups.Groups.emplace_back(group.at("key").get<std::string>(), std::move(paths));
        }
        outFileGroups = std::move(groups);
      }

      if (root.contains("options"))
      {
        for (const auto& [name, value] : root.at("options").items())
        {
          outOptions[name] = value.get<std::string>();
        }
      }

      if (root.contains("camera"))
      {
        const nlohmann::ordered_json& camera = root.at("camera");
        const auto vecToStr = [](const nlohmann::ordered_json& arr)
        {
          return std::format(
            "{}, {}, {}", arr[0].get<double>(), arr[1].get<double>(), arr[2].get<double>());
        };
        outOptions["camera-position"] = vecToStr(camera.at("position"));
        outOptions["camera-focal-point"] = vecToStr(camera.at("focal_point"));
        outOptions["camera-view-up"] = vecToStr(camera.at("view_up"));
        outOptions["camera-view-angle"] = std::format("{}", camera.at("view_angle").get<double>());
      }

      if (root.contains("window"))
      {
        const nlohmann::ordered_json& window = root.at("window");
        outWindowSize =
          std::make_pair(window.at("width").get<int>(), window.at("height").get<int>());

        if (window.contains("left") && window.contains("top"))
        {
          outWindowPosition =
            std::make_pair(window.at("left").get<int>(), window.at("top").get<int>());
        }
      }
    }
    catch (const nlohmann::json::exception& ex)
    {
      f3d::log::error("Could not parse statefile content: ", ex.what());
      return false;
    }

    return true;
  }

  static bool ReadStatefileSource(const std::string& source,
    F3DOptionsTools::OptionsDict& outOptions, std::vector<std::string>& outFiles,
    std::optional<F3DStarter::StatefileFileGroups>& outFileGroups,
    std::optional<std::pair<int, int>>& outWindowSize,
    std::optional<std::pair<int, int>>& outWindowPosition)
  {
    if (source == F3D_PIPED)
    {
      return F3DInternals::ParseStatefileContent(
        std::cin, {}, outOptions, outFiles, outFileGroups, outWindowSize, outWindowPosition);
    }

    return F3DInternals::ParseStatefile(f3d::utils::collapsePath(source), outOptions, outFiles,
      outFileGroups, outWindowSize, outWindowPosition);
  }

  static bool ReadStatefileFromClipboard(F3DOptionsTools::OptionsDict& outOptions,
    std::vector<std::string>& outFiles,
    std::optional<F3DStarter::StatefileFileGroups>& outFileGroups,
    std::optional<std::pair<int, int>>& outWindowSize,
    std::optional<std::pair<int, int>>& outWindowPosition)
  {
    try
    {
      // Read the clipboard through libf3d, which owns clipboard support
      std::istringstream stream(f3d::engine::state::fromClipboard().toString());
      return F3DInternals::ParseStatefileContent(
        stream, {}, outOptions, outFiles, outFileGroups, outWindowSize, outWindowPosition);
    }
    // LCOV_EXCL_START Cannot test clipboard failure in the CI
    catch (const f3d::engine::statefile_exception& ex)
    {
      f3d::log::error(ex.what());
      return false;
    }
    // LCOV_EXCL_STOP
  }

  /* Add the app-specific `file_groups` entry (all file groups, including the ones not currently
   * loaded) to a statefile content produced by libf3d. baseDir is the statefile directory, used to
   * store paths relative to it when contained by it (empty to always store absolute paths) */
  std::string AugmentStatefileContent(const std::string& content, const fs::path& baseDir) const
  {
    const auto storedPath = [&baseDir](const fs::path& file)
    {
      fs::path stored = fs::absolute(file);
      if (!baseDir.empty())
      {
        const fs::path rel = fs::relative(fs::absolute(file), fs::absolute(baseDir));
        if (!rel.empty() && *rel.begin() != "..")
        {
          stored = rel;
        }
      }
      return stored.generic_string();
    };

    nlohmann::ordered_json groups = nlohmann::ordered_json::array();
    for (const auto& [key, paths] : this->FilesGroups)
    {
      nlohmann::ordered_json files = nlohmann::ordered_json::array();
      for (const fs::path& path : paths)
      {
        files.push_back(storedPath(path));
      }
      nlohmann::ordered_json group;
      group["key"] = key;
      group["files"] = files;
      groups.push_back(group);
    }

    nlohmann::ordered_json root = nlohmann::ordered_json::parse(content);
    nlohmann::ordered_json fileGroups;
    fileGroups["current"] = this->CurrentFilesGroupIndex;
    fileGroups["groups"] = groups;
    root["file_groups"] = fileGroups;
    return root.dump(2);
  }

  static bool HasHDRIExtension(const std::string& file)
  {
    std::string ext = fs::path(file).extension().string();
    for (char& c : ext)
    {
      // casting is required on Windows
      c = static_cast<char>(toupper(c));
    }
#if F3D_MODULE_EXR
    if (ext == ".EXR")
    {
      return true;
    }
#endif
    if (ext == ".HDR")
    {
      return true;
    }
    return false;
  }

  static std::string GetVerboseLevelString(f3d::log::VerboseLevel level)
  {
    switch (level)
    {
      case f3d::log::VerboseLevel::QUIET:
        return "quiet";
      case f3d::log::VerboseLevel::ERROR:
        return "error";
      case f3d::log::VerboseLevel::WARN:
        return "warning";
      case f3d::log::VerboseLevel::INFO:
        return "info";
      case f3d::log::VerboseLevel::DEBUG:
        return "debug";
      default:
        return "info";
    }
  }

  static void SetVerboseLevel(const std::string& level, bool forceStdErr)
  {
    // A switch/case over verbose level
    if (level == "quiet")
    {
      f3d::log::setVerboseLevel(f3d::log::VerboseLevel::QUIET, forceStdErr);
    }
    else if (level == "error")
    {
      f3d::log::setVerboseLevel(f3d::log::VerboseLevel::ERROR, forceStdErr);
    }
    else if (level == "warning")
    {
      f3d::log::setVerboseLevel(f3d::log::VerboseLevel::WARN, forceStdErr);
    }
    else if (level == "info")
    {
      f3d::log::setVerboseLevel(f3d::log::VerboseLevel::INFO, forceStdErr);
    }
    else if (level == "debug")
    {
      f3d::log::setVerboseLevel(f3d::log::VerboseLevel::DEBUG, forceStdErr);
    }
    else
    {
      f3d::log::warn("Unrecognized verbose level: ", level,
        ", Ignoring. Possible values are quiet, error, warning, info, debug");
    }

    if (forceStdErr)
    {
      f3d::log::info(
        "Standard output is reserved for piped data, all log types including debug and "
        "info levels are redirected to stderr");
    }
  }

#if F3D_MODULE_DMON
  static void dmonFolderChanged(
    dmon_watch_id, dmon_action, const char*, const char* filename, const char*, void* userData)
  {
    F3DStarter* self = reinterpret_cast<F3DStarter*>(userData);
    const std::scoped_lock lock(self->Internals->FilesToWatchMutex);
    if (std::ranges::find_if(self->Internals->FilesToWatch, [&](const auto& path)
          { return path.filename() == filename; }) != self->Internals->FilesToWatch.end())
    {
      self->Internals->ReloadFileRequested = true;
    }
  }
#endif

  void addOutputImageMetadata(f3d::image& image)
  {
    std::stringstream cameraMetadata;
    {
      const auto state = Engine->getWindow().getCamera().getState();
      const auto vec3toJson = [](const std::array<double, 3>& v)
      {
        std::stringstream ss;
        ss << "[" << v[0] << ", " << v[1] << ", " << v[2] << "]";
        return ss.str();
      };
      cameraMetadata << "{\n";
      cameraMetadata << "  \"position\": " << vec3toJson(state.position) << ",\n";
      cameraMetadata << "  \"focalPoint\": " << vec3toJson(state.focalPoint) << ",\n";
      cameraMetadata << "  \"viewUp\": " << vec3toJson(state.viewUp) << ",\n";
      cameraMetadata << "  \"viewAngle\": " << state.viewAngle << "\n";
      cameraMetadata << "}\n";
    }

    image.setMetadata("camera", cameraMetadata.str());
  }

  /**
   * Render image and save to file or stdout.
   * Returns true on success, false on failure (error already logged).
   */
  bool renderAndSave(f3d::window& window, const f3d::utils::string_template& outputTemplate,
    bool toStdout, std::optional<int> frame = std::nullopt)
  {
    f3d::image img = window.renderToImage(AppOptions.NoBackground);
    addOutputImageMetadata(img);

    if (toStdout)
    {
      const auto buffer = img.saveBuffer();
      std::ranges::copy(buffer, std::ostreambuf_iterator(std::cout));
      f3d::log::debug("Output image saved to stdout");
    }
    else
    {
      const fs::path outputPath = finalizeFilenameTemplate(outputTemplate, frame);
      try
      {
        img.save(outputPath);
      }
      catch (const f3d::image::write_exception& ex)
      {
        f3d::log::error("Could not write output: ", ex.what());
        return false;
      }
      f3d::log::debug("Output image saved to ", outputPath);
    }
    return true;
  }

  /**
   * Create a filename template and substitute the following variables:
   * - `{app}`: application name (ie. `F3D`)
   * - `{version}`: application version (eg. `2.4.0`)
   * - `{version_full}`: full application version (eg. `2.4.0-abcdefgh`)
   * - `{model}`: current model filename without extension (eg. `foo` for `/home/user/foo.glb`)
   * - `{model.ext}`: current model filename with extension (eg. `foo.glb` for `/home/user/foo.glb`)
   * - `{model_ext}`: current model filename extension (eg. `glb` for `/home/user/foo.glb`)
   * - `{date}`: current date in YYYYMMDD format
   * - `{date:format}`: current date as per C++'s `std::put_time` format
   */
  f3d::utils::string_template prepareFilenameTemplate(const fs::path& templatePath)
  {
    const std::regex dateRe("date:?(.*)");

    /* Return a file related string depending on the currently loaded files, or the empty string if
     * a single file is loaded */
    const auto fileCheck = [&]()
    {
      if (this->LoadedFiles.empty())
      {
        return "no_file";
      }
      else if (this->LoadedFiles.size() > 1)
      {
        return "multi_file";
      }
      else
      {
        return "";
      }
    };

    /* return value for template variable name (eg. `app` -> `F3D`) */
    const auto variableLookup = [&](const std::string& var)
    {
      if (var == "app")
      {
        return F3D::AppName;
      }
      else if (var == "version")
      {
        return F3D::AppVersion;
      }
      else if (var == "version_full")
      {
        return F3D::AppVersionFull;
      }
      else if (var == "model")
      {
        std::string output = fileCheck();
        if (output.empty())
        {
          output = this->LoadedFiles[0].stem().string();
        }
        return output;
      }
      else if (var == "model.ext")
      {
        std::string output = fileCheck();
        if (output.empty())
        {
          output = this->LoadedFiles[0].filename().string();
        }
        return output;
      }
      else if (var == "model_ext")
      {
        std::string output = fileCheck();
        if (output.empty())
        {
          output = this->LoadedFiles[0].extension().string().substr(1);
        }
        return output;
      }
      else if (std::regex_match(var, dateRe))
      {
        auto fmt = std::regex_replace(var, dateRe, "$1");
        if (fmt.empty())
        {
          fmt = "%Y%m%d";
        }
        const std::time_t t = std::time(nullptr);
        std::stringstream ss;
        ss << std::put_time(std::localtime(&t), fmt.c_str());
        std::string formatted = ss.str();
        if (formatted == fmt)
        {
          f3d::log::warn("invalid date format for \"", var, "\"");
        }
        return formatted;
      }
      throw f3d::utils::string_template::lookup_error(var);
    };

    f3d::utils::string_template stringTemplate(templatePath.string());
    stringTemplate.substitute(variableLookup);

    return stringTemplate;
  }

  /**
   * Substitute the following variables and return as an `fs::path`
   * - `{frame}`: current animation frame number (when outputting multiple frames)
   * - `{frame:2}`, `{frame:3}`, ...: zero-padded animation frame number
   * - `{n}`: auto-incremented number to make filename unique (up to 1000000)
   * - `{n:2}`, `{n:3}`, ...: zero-padded auto-incremented number to make filename unique
   *   (up to 1000000)
   */
  fs::path finalizeFilenameTemplate(f3d::utils::string_template stringTemplate,
    std::optional<int> frame = std::nullopt, bool existing = false)
  {
    const std::regex frameRe("frame(:(.*))?");
    const std::regex numberingRe("n(:(.*))?");
    constexpr size_t maxNumberingAttempts = 1000000;

    const auto variableLookup = [&](const std::string& var)
    {
      if (std::regex_match(var, frameRe))
      {
        if (!frame.has_value())
        {
          f3d::log::warn("{frame} variable can only be used when outputting animation frames");
          throw f3d::utils::string_template::lookup_error(var);
        }
        std::stringstream formattedFrame;
        const std::string fmt = std::regex_replace(var, frameRe, "$2");
        try
        {
          formattedFrame << std::setfill('0') << std::setw(std::stoi(fmt)) << frame.value();
        }
        catch (std::invalid_argument&)
        {
          if (!fmt.empty())
          {
            f3d::log::warn("ignoring invalid frame format for \"", var, "\"");
          }
          formattedFrame << std::setw(0) << frame.value();
        }
        return formattedFrame.str();
      }
      throw f3d::utils::string_template::lookup_error(var);
    };

    stringTemplate.substitute(variableLookup);

    /* return if there's no numbering to be done */
    if (!stringTemplate.hasVariable(numberingRe))
    {
      return { stringTemplate.str() };
    }

    const auto numberingLookup = [&](const size_t number)
    {
      return [&numberingRe, number](const std::string& var)
      {
        if (std::regex_match(var, numberingRe))
        {
          std::stringstream formattedNumber;
          const std::string fmt = std::regex_replace(var, numberingRe, "$2");
          try
          {
            formattedNumber << std::setfill('0') << std::setw(std::stoi(fmt)) << number;
          }
          catch (std::invalid_argument&)
          {
            if (!fmt.empty() && number == 1) /* avoid spamming the log */
            {
              f3d::log::warn("ignoring invalid number format for \"", var, "\"");
            }
            formattedNumber << std::setw(0) << number;
          }
          return std::regex_replace(var, numberingRe, formattedNumber.str());
        }
        throw f3d::utils::string_template::lookup_error(var);
      };
    };

    /* Substitute an incrementing number: when saving, stop at the first free filename; when loading
     * (existing), return the last existing filename instead so the most recent save is reloaded
     */
    const auto makeCandidate = [&](size_t i)
    { return f3d::utils::string_template(stringTemplate).substitute(numberingLookup(i)).str(); };
    for (size_t i = 1; i <= maxNumberingAttempts; ++i)
    {
      const std::string candidate = makeCandidate(i);
      if (!fs::exists(candidate))
      {
        return { existing && i > 1 ? makeCandidate(i - 1) : candidate };
      }
    }
    throw std::runtime_error("could not find available unique filename after " +
      std::to_string(maxNumberingAttempts) + " attempts");
  }

  static bool PatternMatched(const std::string& source, const std::string& matchType,
    const std::string& match, const std::string& inputFile)
  {
    static std::set<std::string> erroredPatterns;
    if (matchType == "exact")
    {
      return match == inputFile;
    }
    else
    {
      try
      {
        const std::regex re(matchType == "glob"
            ? f3d::utils::globToRegex(match, fs::path::preferred_separator)
            : match,
          std::regex_constants::icase);
        return std::regex_match(inputFile, re);
      }
      catch (const f3d::utils::glob_exception& ex)
      {
        if (auto [it, inserted] = erroredPatterns.emplace(match); inserted)
        {
          f3d::log::error("There was an error in the config ", source, " for glob pattern `", match,
            "`: ", ex.what());
        }
        return false;
      }
      catch (const std::regex_error& ex)
      {
        if (auto [it, inserted] = erroredPatterns.emplace(match); inserted)
        {
          f3d::log::error("There was an error in the config ", source, " for ", matchType,
            " pattern `", match, "`: ", ex.what());
        }
        return false;
      }
    }
  }

  static std::string FormatOrigin(
    const std::string& source, const std::string& matchType, const std::string& match)
  {
    if (source.empty())
    {
      return match;
    }

    return std::format("{}:`{}` ({})", source, match, matchType);
  }

  static void PrintLoggingMap(const std::map<std::string, log_entry_t>& loggingMap, char sep)
  {
    for (const auto& [key, tuple] : loggingMap)
    {
      const auto& [bindStr, source, matchType, match, commands] = tuple;
      const std::string origin = F3DInternals::FormatOrigin(source, matchType, match);
      f3d::log::debug(" '", bindStr, "' ", sep, " '", F3DOptionsTools::ConvertToString(commands),
        "' from ", origin);
    }
    f3d::log::debug("");
  }

  void UpdateOptions(const std::vector<F3DOptionsTools::OptionsEntries>& entriesVector,
    const std::vector<fs::path>& paths, bool quiet)
  {
    assert(!paths.empty());

    if (!quiet)
    {
      f3d::log::debug("Updating Options:");
    }

    // Initialize libf3dOptions
    f3d::options libOptions;
    this->ShaderUniforms.clear();
#if F3D_MODULE_UI
#if F3D_MODULE_TINYFILEDIALOGS
    libOptions.ui.drop_zone.custom_binds = "None+Drop Ctrl+O None+F1";
#else
    libOptions.ui.drop_zone.custom_binds = "None+Drop None+F1";
#endif
#endif

    // Copy appOptions
    F3DOptionsTools::OptionsDict appOptions = F3DOptionsTools::DefaultAppOptions;

    // Logging specific map
    const bool logOptions = this->AppOptions.VerboseLevel == "debug" && !quiet;
    std::map<std::string, log_entry_t> loggingMap;

    // For each input file, order matters
    for (const auto& tmpPath : paths)
    {
      const std::string inputFile = tmpPath.string();
      // For each config entries, ordered by priority
      for (const auto& entries : entriesVector)
      {
        // For each entry (eg: different config files)
        for (const auto& [conf, source, matchType, match] : entries)
        {
          // If the source is empty, there is no pattern, all options applies
          // Note: An empty inputFile matches with ".*"
          if (source.empty() || F3DInternals::PatternMatched(source, matchType, match, inputFile))
          {
            // For each option key/value
            for (const auto& [key, value] : conf)
            {
              // Check in appOptions first
              auto appIter = appOptions.find(key);
              if (appIter != appOptions.end())
              {
                appOptions[key] = value;
                if (logOptions)
                {
                  loggingMap[key] = std::tuple(key, source, matchType, match, value);
                }
                continue;
              }

              // Custom uniforms of the final shader
              constexpr std::string_view shaderPrefix = "shader.";
              if (key.starts_with(shaderPrefix))
              {
                const std::string uniformName = key.substr(shaderPrefix.size());
                std::vector<double> components;
                if (F3DOptionsTools::Parse(value, components) && !components.empty() &&
                  components.size() <= 4)
                {
                  std::vector<float> fComponents(components.size());
                  std::ranges::transform(components, fComponents.begin(),
                    [](const double component) { return static_cast<float>(component); });
                  this->ShaderUniforms[uniformName] = std::move(fComponents);
                }
                else if (!quiet)
                {
                  const std::string valueString = F3DOptionsTools::ConvertToString(value);
                  f3d::log::warn(
                    "Could not parse '", valueString, "' as 1 to 4 floats for '", key, "'");
                }
                continue;
              }

              // handle deprecated options
              if (key == "raytracing")
              {
                f3d::log::warn(
                  "Option 'raytracing' is deprecated, use 'rendering-mode=ospray' instead");
                libOptions.render.mode = "ospray";
                continue;
              }

              // Convert key into a libf3d option name if possible
              std::string keyForLog = key;
              for (const auto& libf3dOption : F3DOptionsTools::ConvertToLibf3dOptions(key, value))
              {
                auto [libf3dOptionName, libf3dOptionValue] = libf3dOption;
                auto log_option = [&](const std::string& keyForLog_, const std::string& str_value)
                {
                  // Log the option if needed
                  if (logOptions)
                  {
                    loggingMap[libf3dOptionName] =
                      std::tuple(keyForLog_, source, matchType, match, str_value);
                  }
                };
                try
                {
                  if (libf3dOptionName == "reset")
                  {
                    apply_to_all(libf3dOptionValue,
                      [&libOptions, &keyForLog, &log_option](const std::string& optionValue)
                      {
                        HandleReset(libOptions, keyForLog, optionValue);
                        log_option("reset", optionValue);
                      });
                  }
                  else if (libf3dOptionName == "define")
                  {
                    apply_to_all(libf3dOptionValue,
                      [&libOptions, &keyForLog, &log_option, &quiet](const std::string& optionValue)
                      {
                        auto value_str = HandleDefine(libOptions, keyForLog, optionValue, quiet);
                        log_option(keyForLog, value_str);
                      });
                  }
                  else
                  {
                    apply_to_all(libf3dOptionValue,
                      [&libOptions, &libf3dOptionName, &keyForLog, &log_option](
                        const std::string& optionValue)
                      {
                        libOptions.setAsString(libf3dOptionName, optionValue);
                        log_option(keyForLog, optionValue);
                      });
                  }
                }
                catch (const f3d::options::parsing_exception& ex)
                {
                  if (!quiet)
                  {
                    const std::string origin = F3DInternals::FormatOrigin(source, matchType, match);
                    f3d::log::warn("Could not set '", keyForLog, "' to '",
                      F3DOptionsTools::ConvertToString(libf3dOptionValue), "' from ", origin,
                      " because: ", ex.what());
                  }
                }
                catch (const f3d::options::inexistent_exception&)
                {
                  if (!quiet)
                  {
                    const std::string origin = F3DInternals::FormatOrigin(source, matchType, match);
                    auto [closestName, dist] = F3DOptionsTools::GetClosestOption(keyForLog, true);
                    f3d::log::warn("'", keyForLog, "' option from ", origin,
                      " does not exists , did you mean '", closestName, "'?");
                  }
                }
              }
            }
          }
        }
      }
    }

    F3DInternals::PrintLoggingMap(loggingMap, '=');

    // Update typed app options from the string version
    this->UpdateTypedAppOptions(appOptions);

    // Update Verbose level as soon as possible, redirecting logs to stderr whenever data is
    // written to stdout so it stays usable when piped
    F3DInternals::SetVerboseLevel(this->AppOptions.VerboseLevel,
      this->AppOptions.Output == F3D_PIPED || this->AppOptions.SaveStatefile == F3D_PIPED);

    // Load any new plugins
    F3DPluginsTools::LoadPlugins(this->AppOptions.Plugins, this->AppOptions.PluginsPath);

    // Update libf3d options
    this->LibOptions = libOptions;

    // Update options that depends on both libf3d and app options
    // Note that this should not be used for interactive options
    // As this break the logic of updating options by priority
    // TODO: Rework to avoid this
    this->UpdateInterdependantOptions();
  }

  /**
   * Parse a named string option from appOptions into provided typed option.
   */
  template<typename T>
  void ParseOption(
    const F3DOptionsTools::OptionsDict& appOptions, const std::string& name, T& option)
  {
    if (!F3DOptionsTools::Parse(appOptions.at(name), option))
    {
      f3d::log::warn("Could not parse '" + F3DOptionsTools::ConvertToString(appOptions.at(name)) +
        "' into '" + name + "' option");
    }
  }

  /**
   * Parse a named string option from appOptions into provided typed optional option.
   * If the string is empty, set it to nullopt
   */
  template<typename T>
  void ParseOption(const F3DOptionsTools::OptionsDict& appOptions, const std::string& name,
    std::optional<T>& option)
  {
    const std::string& optStr = F3DOptionsTools::ConvertToString(appOptions.at(name));
    if (optStr.empty())
    {
      option = std::nullopt;
    }
    else
    {
      T localOption{};
      this->ParseOption(appOptions, name, localOption);
      option = localOption;
    }
  }

  void UpdateTypedAppOptions(const F3DOptionsTools::OptionsDict& appOptions)
  {
    // Update typed app options from app options
    this->ParseOption(appOptions, "output", this->AppOptions.Output);
    this->ParseOption(appOptions, "output-video", this->AppOptions.OutputVideo);
    this->ParseOption(appOptions, "video-encoder", this->AppOptions.VideoEncoder);
    this->ParseOption(appOptions, "video-bitrate", this->AppOptions.VideoBitrate);
    this->ParseOption(appOptions, "video-low-latency", this->AppOptions.VideoLowLatency);
    this->ParseOption(appOptions, "load-statefile", this->AppOptions.LoadStatefile);
    this->ParseOption(appOptions, "save-statefile", this->AppOptions.SaveStatefile);
    this->ParseOption(appOptions, "statefile-filename", this->AppOptions.StatefileFilename);
    this->ParseOption(appOptions, "list-bindings", this->AppOptions.BindingsList);
    this->ParseOption(appOptions, "no-background", this->AppOptions.NoBackground);
    this->ParseOption(appOptions, "no-render", this->AppOptions.NoRender);
    this->ParseOption(appOptions, "no-cache", this->AppOptions.NoCache);
    this->ParseOption(appOptions, "offscreen", this->AppOptions.OffScreen);
    this->ParseOption(appOptions, "rendering-backend", this->AppOptions.RenderingBackend);
    this->ParseOption(appOptions, "max-size", this->AppOptions.MaxSize);
    this->ParseOption(appOptions, "animation-time", this->AppOptions.AnimationTime);
    this->ParseOption(appOptions, "frame-rate", this->AppOptions.FrameRate);
    this->ParseOption(appOptions, "watch", this->AppOptions.Watch);
    this->ParseOption(appOptions, "load-plugins", this->AppOptions.Plugins);
    this->ParseOption(appOptions, "plugins-path", this->AppOptions.PluginsPath);
    this->ParseOption(appOptions, "screenshot-filename", this->AppOptions.ScreenshotFilename);
    this->ParseOption(appOptions, "verbose", this->AppOptions.VerboseLevel);
    this->ParseOption(appOptions, "multi-file-mode", this->AppOptions.MultiFileMode);
    this->ParseOption(appOptions, "multi-file-regex", this->AppOptions.MultiFileRegex);
    this->ParseOption(appOptions, "recursive-dir-add", this->AppOptions.RecursiveDirAdd);
    this->ParseOption(
      appOptions, "remove-empty-file-groups", this->AppOptions.RemoveEmptyFileGroups);
    this->ParseOption(appOptions, "resolution", this->AppOptions.Resolution);
    this->ParseOption(appOptions, "position", this->AppOptions.Position);
    this->ParseOption(appOptions, "colormap-file", this->AppOptions.ColorMapFile);
    this->ParseOption(appOptions, "final-shader-file", this->AppOptions.FinalShaderFile);
    this->ParseOption(appOptions, "volume-opacity-file", this->AppOptions.OpacityMapFile);

    this->ParseOption(appOptions, "camera-position", this->AppOptions.CamConf.CameraPosition);
    this->ParseOption(appOptions, "camera-focal-point", this->AppOptions.CamConf.CameraFocalPoint);
    this->ParseOption(appOptions, "camera-view-up", this->AppOptions.CamConf.CameraViewUp);
    this->ParseOption(appOptions, "camera-view-angle", this->AppOptions.CamConf.CameraViewAngle);
    this->ParseOption(appOptions, "camera-direction", this->AppOptions.CamConf.CameraDirection);
    this->ParseOption(appOptions, "camera-zoom-factor", this->AppOptions.CamConf.CameraZoomFactor);
    this->ParseOption(
      appOptions, "camera-azimuth-angle", this->AppOptions.CamConf.CameraAzimuthAngle);
    this->ParseOption(
      appOptions, "camera-elevation-angle", this->AppOptions.CamConf.CameraElevationAngle);

    this->ParseOption(appOptions, "reference", this->AppOptions.Reference);
    this->ParseOption(appOptions, "reference-threshold", this->AppOptions.RefThreshold);
    this->ParseOption(
      appOptions, "interaction-test-record", this->AppOptions.InteractionTestRecordFile);
    this->ParseOption(
      appOptions, "interaction-test-play", this->AppOptions.InteractionTestPlayFile);
    this->ParseOption(appOptions, "command-script", this->AppOptions.CommandScriptFile);
  }

  void UpdateInterdependantOptions()
  {
    // colormap-file and colormap are interdependent
    const std::string& colorMapFile = this->AppOptions.ColorMapFile;
    if (!colorMapFile.empty())
    {
      const fs::path fullPath = F3DResourcesTools::FindImage(colorMapFile);

      if (!fullPath.empty())
      {
        this->LibOptions.model.scivis.colormap = F3DResourcesTools::ReadColorMap(fullPath);
      }
      else
      {
        f3d::log::error("Cannot find the colormap ", colorMapFile);
        this->LibOptions.model.scivis.colormap = f3d::colormap_t();
      }
    }

    // final-shader-file and final-shader are interdependent
    const std::string& finalShaderFile = this->AppOptions.FinalShaderFile;
    if (!finalShaderFile.empty())
    {
      const fs::path fullPath = F3DResourcesTools::FindShader(finalShaderFile);

      if (!fullPath.empty())
      {
        this->LibOptions.render.effect.final_shader = F3DResourcesTools::ReadShader(fullPath);
      }
      else
      {
        f3d::log::error("Cannot find the final shader ", finalShaderFile);
        this->LibOptions.render.effect.final_shader = "";
      }
    }

    // opacity_map file and opacity_map are interdependent
    const std::string& opacityMapFile = this->AppOptions.OpacityMapFile;
    if (!opacityMapFile.empty() && std::filesystem::exists(opacityMapFile) &&
      std::filesystem::is_regular_file(opacityMapFile))
    {
      const fs::path fullPath(f3d::utils::collapsePath(opacityMapFile));
      this->LibOptions.model.scivis.opacity_map = F3DResourcesTools::ReadOpacity(fullPath);

      const std::vector<double>& opacityMap = this->LibOptions.model.scivis.opacity_map;
      if (opacityMap.empty())
      {
        f3d::log::error("Cannot read the opacity map ", opacityMapFile);
        this->LibOptions.model.scivis.opacity_map = { 0.0, 0.0, 1.0, 1.0 };
      }
    }
  }

  void ApplyPositionAndResolution()
  {
    if (!this->AppOptions.NoRender)
    {
      f3d::window& window = this->Engine->getWindow();
      if (this->AppOptions.Resolution.size() == 2 && this->AppOptions.RenderingBackend != "xr")
      {
        const double dpiScale = window.getDPIScale();
        const int width = static_cast<int>(this->AppOptions.Resolution[0] * dpiScale);
        const int height = static_cast<int>(this->AppOptions.Resolution[1] * dpiScale);

        f3d::log::debug(
          "Applying window resolution ", width, "x", height, " with a DPI scale of ", dpiScale);

        window.setSize(width, height);
      }
      else if (!this->AppOptions.Resolution.empty() && this->AppOptions.RenderingBackend != "xr")
      {
        f3d::log::warn("Provided resolution could not be applied");
      }

      if (this->AppOptions.Position.size() == 2)
      {
        window.setPosition(this->AppOptions.Position[0], this->AppOptions.Position[1]);
      }
      else
      {
        if (!this->AppOptions.Position.empty())
        {
          f3d::log::warn("Provided position could not be applied");
        }

#ifdef __APPLE__
        // The default position (50, 50) in VTK on MacOS is not a great fit for F3D as it can be
        // partially hidden because the position correspond to the upper left corner and the Y
        // position is defined from the bottom of the screen. Position it somewhere it makes sense.
        window.setPosition(100, 800);
#endif
      }
    }
  }

  // Update bindings by initializing them and adding the app and config bindings
  void UpdateBindings(const std::vector<fs::path>& paths)
  {
    if (!this->AppOptions.NoRender)
    {
      // std::vector<std::string> -> std::string for printing
      auto vecToString = [](const std::vector<std::string>& vec)
      {
        std::string ret;
        for (const std::string& val : vec)
        {
          ret += "`";
          ret += val;
          ret += "` ";
        }
        return ret;
      };

      // "doc", ""
      auto docString = [](const std::string& doc) { return std::make_pair(doc, ""); };

      auto docStringVec = [&](const std::vector<std::string>& docs)
      { return std::make_pair(vecToString(docs), ""); };

      using mod_t = f3d::interaction_bind_t::ModifierKeys;

      f3d::interactor& interactor = this->Engine->getInteractor();
      interactor.initBindings();

      // clang-format off
      interactor.addBinding({.Bind = { mod_t::NONE, "Up" }, .Commands = {"load_previous_file_group"}, .Group = "Others", .DocCallback = std::bind(docString, "Load previous file group")});
      interactor.addBinding({.Bind = { mod_t::NONE, "Down" }, .Commands = {"load_next_file_group"}, .Group = "Others", .DocCallback = std::bind(docString, "Load next file group")});
      interactor.addBinding({.Bind = { mod_t::CTRL, "Up" }, .Commands = {"load_previous_file_group true"}, .Group = "Others", .DocCallback = std::bind(docString, "Load previous file group, keeping camera")});
      interactor.addBinding({.Bind = { mod_t::CTRL, "Down" }, .Commands = {"load_next_file_group true"}, .Group = "Others", .DocCallback = std::bind(docString, "Load next file group, keeping camera")});
      interactor.addBinding({.Bind = { mod_t::NONE, "F5" }, .Commands = {"reload_current_file_group"}, .Group = "Others", .DocCallback = std::bind(docString, "Reload current file group")});
      interactor.addBinding({.Bind = { mod_t::CTRL_SHIFT, "R" }, .Commands = {"add_current_directories"}, .Group = "Others", .DocCallback = std::bind(docString, "Add files from dir of current file")});
      interactor.addBinding({.Bind = { mod_t::NONE, "F12" }, .Commands = {"take_screenshot"}, .Group = "Others", .DocCallback = std::bind(docString, "Take a screenshot")});
#if F3D_MODULE_CLIP
      interactor.addBinding({.Bind = { mod_t::SHIFT, "F12" }, .Commands = {"take_screenshot_to_clipboard"}, .Group = "Others", .DocCallback = std::bind(docString, "Copy a screenshot to the clipboard")});
#endif
#if F3D_MODULE_TINYFILEDIALOGS
      interactor.addBinding({.Bind = { mod_t::CTRL, "S" }, .Commands = {"save_statefile_dialog"}, .Group = "Others", .DocCallback = std::bind(docString, "Save a statefile (file dialog)")});
      interactor.addBinding({.Bind = { mod_t::CTRL, "L" }, .Commands = {"load_statefile_dialog"}, .Group = "Others", .DocCallback = std::bind(docString, "Load a statefile (file dialog)")});
#endif
      interactor.addBinding({.Bind = { mod_t::CTRL_SHIFT, "S" }, .Commands = {"save_statefile"}, .Group = "Others", .DocCallback = std::bind(docString, "Save a statefile (auto filename)")});
      interactor.addBinding({.Bind = { mod_t::CTRL_SHIFT, "L" }, .Commands = {"load_statefile"}, .Group = "Others", .DocCallback = std::bind(docString, "Load the last auto-filename statefile")});
#if F3D_MODULE_CLIP
      interactor.addBinding({.Bind = { mod_t::CTRL, "C" }, .Commands = {"save_statefile_to_clipboard"}, .Group = "Others", .DocCallback = std::bind(docString, "Save a statefile to the clipboard")});
      interactor.addBinding({.Bind = { mod_t::CTRL, "V" }, .Commands = {"load_statefile_from_clipboard"}, .Group = "Others", .DocCallback = std::bind(docString, "Load a statefile from the clipboard")});
#endif
#if F3D_MODULE_TINYFILEDIALOGS
      interactor.addBinding({.Bind = { mod_t::CTRL, "O" }, .Commands = {"open_file_dialog"}, .Group = "Others", .DocCallback = std::bind(docString, "Open File Dialog"), .Type = f3d::interactor::BindingType::OTHER, .Notify = true});
#endif
      interactor.addBinding({.Bind = { mod_t::CTRL, "F12" }, .Commands = {"take_minimal_screenshot"}, .Group = "Others", .DocCallback = std::bind(docString, "Take a minimal screenshot")});
#if F3D_MODULE_CLIP
      interactor.addBinding({.Bind = { mod_t::CTRL_SHIFT, "F12" }, .Commands = {"take_minimal_screenshot_to_clipboard"}, .Group = "Others", .DocCallback = std::bind(docString, "Copy a minimal screenshot to the clipboard")});
#endif

      // This replace an existing default binding command in the libf3d
      interactor.removeBinding({ mod_t::NONE, "Drop" });
      interactor.addBinding({.Bind = { mod_t::NONE, "Drop" }, .Commands = {"add_files_or_set_hdri"}, .Group = "Others", .DocCallback = std::bind(docString, "Load dropped files, folder or HDRI"), .Type = f3d::interactor::BindingType::OTHER, .Notify = true});
      interactor.addBinding({.Bind = { mod_t::CTRL, "Drop" }, .Commands = {"add_files"}, .Group = "Others", .DocCallback = std::bind(docString, "Load dropped files or folder"), .Type = f3d::interactor::BindingType::OTHER, .Notify = true});
      interactor.addBinding({.Bind = { mod_t::SHIFT, "Drop" }, .Commands = {"set_hdri"}, .Group = "Others", .DocCallback = std::bind(docString, "Set HDRI and use it"), .Type = f3d::interactor::BindingType::OTHER, .Notify = true});

      interactor.removeBinding({mod_t::CTRL, "Q"});
      interactor.addBinding({.Bind = {mod_t::CTRL, "Q"}, .Commands = {"exit"}, .Group = "Others", .DocCallback = std::bind(docString, "Quit"), .Type = f3d::interactor::BindingType::OTHER, .Notify = true});
      // clang-format on

      f3d::log::debug("Adding config defined bindings if any: ");
      const bool logBindings = this->AppOptions.VerboseLevel == "debug";
      std::map<std::string, log_entry_t> loggingMap;

      // For each input file, order matters
      for (const auto& tmpPath : paths)
      {
        const std::string inputFile = tmpPath.string();
        for (const auto& [bindings, source, matchType, match] : this->ConfigBindingsEntries)
        {
          // If the source is empty, there is no pattern, all bindings applies
          // Note: An empty inputFile matches with ".*"
          if (source.empty() || F3DInternals::PatternMatched(source, matchType, match, inputFile))
          {
            // For each interaction bindings
            for (const auto& [bindStr, commands] : bindings)
            {
              if (logBindings)
              {
                // XXX: Formatting could be improved
                loggingMap.emplace(
                  bindStr, std::tuple(bindStr, source, matchType, match, vecToString(commands)));
              }

              const f3d::interaction_bind_t bind = f3d::interaction_bind_t::parse(bindStr);
              interactor.removeBinding(bind);
              interactor.addBinding({ .Bind = bind,
                .Commands = commands,
                .Group = "Config",
                .DocCallback = std::bind(docStringVec, commands) });
            }
          }
        }
      }
      F3DInternals::PrintLoggingMap(loggingMap, ':');
    }
  }

  // Recover a set of parent paths from paths
  template<typename T>
  static std::set<fs::path> ParentPaths(const T& paths)
  {
    std::set<fs::path> parents;
    for (const auto& tmpPath : paths)
    {
      parents.insert(tmpPath.parent_path());
    }
    return parents;
  }

  static void SigCallback(int)
  {
    if (GlobalInteractor)
    {
      GlobalInteractor->requestStop();
      GlobalInteractor = nullptr;
    }
  }

  F3DAppOptions AppOptions;
  f3d::options LibOptions;
  std::map<std::string, std::vector<float>> ShaderUniforms;

  void ApplyOptionsToEngine()
  {
    this->Engine->setOptions(this->LibOptions);

    try
    {
      if (!this->ShaderUniforms.empty())
      {
        this->Engine->getWindow().setShaderUniforms(this->ShaderUniforms);
      }
    }
    catch (const f3d::engine::no_window_exception& ex)
    {
      f3d::log::warn("Failed to apply shader uniforms: ", ex.what());
    }
  }
  fs::path CacheFilePath() const
  {
    const fs::path cacheDir = this->Engine->getCachePath();
    return cacheDir.empty() ? fs::path() : cacheDir / "cache.json";
  }

  /* Recover the cached window geometry as app options, so that it goes through the regular
   * options precedence as the weakest source. Empty when there is nothing usable to restore. */
  F3DOptionsTools::OptionsDict ReadCachedWindowGeometry() const
  {
    F3DOptionsTools::OptionsDict geometry;
    const fs::path cachePath = this->CacheFilePath();
    if (cachePath.empty())
    {
      return geometry;
    }

    try
    {
      std::ifstream stream(cachePath);
      if (!stream.is_open())
      {
        return geometry;
      }

      std::stringstream buffer;
      buffer << stream.rdbuf();

      const nlohmann::ordered_json root = nlohmann::ordered_json::parse(buffer.str());
      if (root.contains("window"))
      {
        const nlohmann::ordered_json& windowJson = root.at("window");
        if (windowJson.contains("width") && windowJson.contains("height"))
        {
          geometry["resolution"] = std::format(
            "{}, {}", windowJson.at("width").get<int>(), windowJson.at("height").get<int>());
        }
        if (windowJson.contains("left") && windowJson.contains("top"))
        {
          geometry["position"] = std::format(
            "{}, {}", windowJson.at("left").get<int>(), windowJson.at("top").get<int>());
        }
      }
    }
    catch (const nlohmann::json::exception& ex)
    {
      f3d::log::debug("Could not parse the cached window geometry: ", ex.what());
      geometry.clear();
    }

    for (const auto& [name, value] : geometry)
    {
      f3d::log::debug(
        "Recovered window ", name, " from cache: ", F3DOptionsTools::ConvertToString(value));
    }
    return geometry;
  }

  /* Record the current window geometry, which can only be queried while the window is still
   * alive. The size is recorded in the same unit as the resolution option, which is scaled by the
   * DPI when applied, so that restoring it does not scale it a second time.
   */
  void RecordWindowGeometry()
  {
    f3d::window& window = this->Engine->getWindow();
    const auto [width, height] = window.getSize();
    const auto [left, top] = window.getPosition();
    const double dpiScale = window.getDPIScale();
    this->LastWindowGeometry = { static_cast<int>(std::lround(width / dpiScale)),
      static_cast<int>(std::lround(height / dpiScale)), left, top };
  }

  /* Store the last recorded window geometry in the cache so that the next run can restore it */
  void CacheWindowGeometry() const
  {
    if (this->LastWindowGeometry.Width > 0 && this->LastWindowGeometry.Height > 0)
    {
      const fs::path cachePath = this->CacheFilePath();
      std::ofstream stream(cachePath);
      if (!stream.is_open())
      {
        // LCOV_EXCL_START Only reached when there is no cache path or when it is not writable and
        // only once an interactive window has been closed, which the coverage CI never does
        // with such a path
        f3d::log::debug("Could not open ", cachePath.string(), " to cache the window geometry");
        return;
        // LCOV_EXCL_STOP
      }

      nlohmann::ordered_json windowJson;
      windowJson["width"] = this->LastWindowGeometry.Width;
      windowJson["height"] = this->LastWindowGeometry.Height;
      windowJson["left"] = this->LastWindowGeometry.Left;
      windowJson["top"] = this->LastWindowGeometry.Top;

      nlohmann::ordered_json root;
      root["window"] = windowJson;

      stream << root.dump(2);
      f3d::log::debug("Window geometry ", this->LastWindowGeometry.Width, "x",
        this->LastWindowGeometry.Height, " at ", this->LastWindowGeometry.Left, ",",
        this->LastWindowGeometry.Top, " cached in ", cachePath.string());
    }
  }

  struct WindowGeometry
  {
    int Width = 0;
    int Height = 0;
    int Left = 0;
    int Top = 0;
  };
  WindowGeometry LastWindowGeometry;

  F3DOptionsTools::OptionsEntries CachedOptionsEntries;
  F3DOptionsTools::OptionsEntries StatefileOptionsEntries;
  F3DOptionsTools::OptionsEntries RuntimeStatefileOptionsEntries;
  F3DOptionsTools::OptionsEntries ConfigOptionsEntries;
  F3DOptionsTools::OptionsEntries CLIOptionsEntries;
  F3DOptionsTools::OptionsEntries DynamicOptionsEntries;
  F3DOptionsTools::OptionsEntries ImperativeConfigOptionsEntries;
  F3DConfigFileTools::BindingsEntries ConfigBindingsEntries;
  std::vector<fs::path> ConfigPaths;
  std::string UserConfig;
  std::unique_ptr<f3d::engine> Engine;
  std::vector<std::pair<std::string, std::vector<fs::path>>> FilesGroups;
  std::vector<fs::path> LoadedFiles;
  std::set<fs::path> FilesToWatch;
  int CurrentFilesGroupIndex = -1;
  std::vector<std::byte> PipedBuffer;

#if F3D_MODULE_DMON
  // dmon related
  std::mutex FilesToWatchMutex;
  std::map<fs::path, dmon_watch_id> FolderWatchIds;
#endif

  // Event loop atomics
  std::atomic<bool> ReloadFileRequested = false;
};

//----------------------------------------------------------------------------
F3DStarter::F3DStarter()
  : Internals(std::make_unique<F3DStarter::F3DInternals>())
{
#if F3D_MODULE_DMON
  // Initialize dmon
  dmon_init();
#endif
}

//----------------------------------------------------------------------------
F3DStarter::~F3DStarter()
{
#if F3D_MODULE_DMON
  // deinit dmon
  dmon_deinit();
#endif
}

//----------------------------------------------------------------------------
int F3DStarter::Start(int argc, char** argv)
{
  // Parse CLI Options into an option dict
  std::vector<std::string> inputFiles;
  F3DOptionsTools::OptionsDict cliOptionsDict =
    F3DOptionsTools::ParseCLIOptions(argc, argv, inputFiles);

  // Store in a option entries for easier processing
  this->Internals->CLIOptionsEntries.emplace_back(cliOptionsDict, "", "", "CLI options");

  // Check no-config, config CLI, output and verbose options first
  // XXX: the local variable are initialized manually for simplicity
  // but this duplicate the initialization value as it is present in
  // F3DOptionTools::DefaultAppOptions too
  F3DOptionsTools::OptionsDict::const_iterator iter;

  bool noConfig = false;
  iter = cliOptionsDict.find("no-config");
  if (iter != cliOptionsDict.end())
  {
    if (!F3DOptionsTools::Parse(iter->second, noConfig))
    {
      f3d::log::warn("Could not parse '" + F3DOptionsTools::ConvertToString(iter->second) +
        "' into 'no-config' option, assuming false");
    }
  }

  std::string config;
  if (!noConfig)
  {
    iter = cliOptionsDict.find("config");
    if (iter != cliOptionsDict.end())
    {
      // XXX: Discarding bool return because this cannot return false with a string
      F3DOptionsTools::Parse(iter->second, config);
    }
  }

  this->Internals->UserConfig = config;

  bool renderToStdout = false;
  iter = cliOptionsDict.find("output");
  if (iter != cliOptionsDict.end())
  {
    std::string localOutput;
    // XXX: Discarding bool return because this cannot return false with a string
    F3DOptionsTools::Parse(iter->second, localOutput);
    renderToStdout = localOutput == F3D_PIPED;
  }

  iter = cliOptionsDict.find("output-video");
  if (iter != cliOptionsDict.end())
  {
    std::string localOutput;
    // XXX: Discarding bool return because this cannot return false with a string
    F3DOptionsTools::Parse(iter->second, localOutput);
    renderToStdout = localOutput == F3D_PIPED;
  }

  // The statefile is written to stdout when piped, just like the output image
  bool statefileToStdout = false;
  iter = cliOptionsDict.find("save-statefile");
  if (iter != cliOptionsDict.end())
  {
    std::string localSaveStatefile;
    // XXX: Discarding bool return because this cannot return false with a string
    F3DOptionsTools::Parse(iter->second, localSaveStatefile);
    statefileToStdout = localSaveStatefile == F3D_PIPED;
  }

  this->Internals->AppOptions.VerboseLevel = "info";
  iter = cliOptionsDict.find("verbose");
  if (iter != cliOptionsDict.end())
  {
    // XXX: Discarding bool return because this cannot return false with a string
    F3DOptionsTools::Parse(iter->second, this->Internals->AppOptions.VerboseLevel);
  }

  // Set verbosity level early from command line, redirecting logs to stderr whenever data is
  // written to stdout so it stays usable when piped
  F3DInternals::SetVerboseLevel(
    this->Internals->AppOptions.VerboseLevel, renderToStdout || statefileToStdout);

  f3d::log::debug("========== Initializing Options ==========");

  // Read config files
  if (!noConfig)
  {
    const F3DConfigFileTools::ParsedConfigFiles parsedConfigFiles =
      F3DConfigFileTools::ReadConfigFiles(config);
    this->Internals->ConfigPaths = parsedConfigFiles.ConfigPaths;
    this->Internals->ConfigOptionsEntries = parsedConfigFiles.Options;
    this->Internals->ImperativeConfigOptionsEntries = parsedConfigFiles.ImperativeOptions;
    this->Internals->ConfigBindingsEntries = parsedConfigFiles.Bindings;
  }

  std::string loadStatefile;
  iter = cliOptionsDict.find("load-statefile");
  if (iter != cliOptionsDict.end())
  {
    F3DOptionsTools::Parse(iter->second, loadStatefile);
  }
  std::optional<StatefileFileGroups> statefileFileGroups;
  std::optional<std::pair<int, int>> statefileWindowSize;
  std::optional<std::pair<int, int>> statefileWindowPosition;
  if (!loadStatefile.empty())
  {
    F3DOptionsTools::OptionsDict statefileOptions;
    std::vector<std::string> statefileFiles;
    if (F3DInternals::ReadStatefileSource(loadStatefile, statefileOptions, statefileFiles,
          statefileFileGroups, statefileWindowSize, statefileWindowPosition))
    {
      this->Internals->StatefileOptionsEntries.emplace_back(
        statefileOptions, "", "", "statefile options");
      // When the statefile carries explicit file groups, they are restored as-is below; otherwise
      // fall back to loading the flat file list through the normal file group system, before input
      // files
      if (!statefileFileGroups.has_value())
      {
        inputFiles.insert(inputFiles.begin(), statefileFiles.begin(), statefileFiles.end());
      }
    }
  }

  // Update app and libf3d options based on config entries, with an empty input file
  // config < statefile < cli.
  // Force it to be quiet has another options update happens later.
  this->Internals->UpdateOptions(
    { this->Internals->ConfigOptionsEntries, this->Internals->StatefileOptionsEntries,
      this->Internals->CLIOptionsEntries, this->Internals->ImperativeConfigOptionsEntries },
    { "" }, true);

  const auto& mode = this->Internals->AppOptions.MultiFileMode;
  if (mode != "single" && mode != "all" && mode != "dir")
  {
    f3d::log::warn("Unrecognized multi-file-mode: ", mode, ". Assuming \"single\" mode.");
    this->Internals->AppOptions.MultiFileMode = "single";
  }

  if (!this->Internals->AppOptions.MultiFileRegex.empty())
  {
    try
    {
      const std::regex regex(this->Internals->AppOptions.MultiFileRegex);
    }
    catch (const std::regex_error&)
    {
      f3d::log::error(
        "invalid regular expression: ", std::quoted(this->Internals->AppOptions.MultiFileRegex));
      this->Internals->AppOptions.MultiFileRegex = "";
    }
  }

#if __APPLE__
  // Initialize MacOS delegate
  F3DNSDelegate::InitializeDelegate(this);
#endif

  f3d::log::debug("========== Configuring engine ==========");

  const double deltaTime = 1.0 / this->Internals->AppOptions.FrameRate;

  if (this->Internals->AppOptions.NoRender)
  {
    this->Internals->Engine = std::make_unique<f3d::engine>(f3d::engine::createNone());
  }
  else
  {
    const bool offscreen = !this->Internals->AppOptions.Reference.empty() ||
      !this->Internals->AppOptions.Output.empty() ||
      !this->Internals->AppOptions.OutputVideo.empty() ||
      this->Internals->AppOptions.BindingsList || this->Internals->AppOptions.OffScreen;
    try
    {
      if (this->Internals->AppOptions.RenderingBackend == "egl")
      {
        this->Internals->Engine = std::make_unique<f3d::engine>(f3d::engine::createEGL());
      }
      else if (this->Internals->AppOptions.RenderingBackend == "osmesa")
      {
        this->Internals->Engine = std::make_unique<f3d::engine>(f3d::engine::createOSMesa());
      }
      else if (this->Internals->AppOptions.RenderingBackend == "glx")
      {
        this->Internals->Engine = std::make_unique<f3d::engine>(f3d::engine::createGLX(offscreen));
      }
      else if (this->Internals->AppOptions.RenderingBackend == "wgl")
      {
        this->Internals->Engine = std::make_unique<f3d::engine>(f3d::engine::createWGL(offscreen));
      }
      else if (this->Internals->AppOptions.RenderingBackend == "xr")
      {
        // LCOV_EXCL_START OpenXR not tested yet
        this->Internals->Engine = std::make_unique<f3d::engine>(f3d::engine::createXR());
        // LCOV_EXCL_STOP
      }
      else if (this->Internals->AppOptions.RenderingBackend == "cocoa")
      {
        this->Internals->Engine =
          std::make_unique<f3d::engine>(f3d::engine::createCOCOA(offscreen));
      }
      else
      {
        if (this->Internals->AppOptions.RenderingBackend != "auto")
        {
          f3d::log::warn("--rendering-backend value is invalid, falling back to \"auto\"");
        }
        this->Internals->Engine = std::make_unique<f3d::engine>(f3d::engine::create(offscreen));
      }
    }
    catch (const f3d::context::loading_exception& ex)
    {
      f3d::log::error("Could not load graphic library: ", ex.what());
      return EXIT_FAILURE;
    }
    catch (const f3d::context::symbol_exception& ex)
    {
      f3d::log::error("Could not find needed symbol in graphic library: ", ex.what());
      return EXIT_FAILURE;
    }
    catch (const f3d::engine::no_window_exception& ex)
    {
      f3d::log::error("Could not create the window: ", ex.what());
      return EXIT_FAILURE;
    }
    catch (const f3d::engine::cache_exception& ex)
    {
      f3d::log::error("Could not use default cache directory: ", ex.what());
      return EXIT_FAILURE;
    }

    this->Internals->Engine->setResourcesPath(F3DSystemTools::GetBinaryResourceDirectory());
    this->ResetWindowName();

    this->Internals->Engine->getWindow().setUseHDRICache(!this->Internals->AppOptions.NoCache);

    if (!this->Internals->AppOptions.NoRender && this->Internals->AppOptions.Output.empty() &&
      this->Internals->AppOptions.OutputVideo.empty() &&
      this->Internals->AppOptions.Reference.empty() && !this->Internals->AppOptions.OffScreen &&
      !this->Internals->AppOptions.NoCache)
    {
      const F3DOptionsTools::OptionsDict cachedGeometry =
        this->Internals->ReadCachedWindowGeometry();
      if (!cachedGeometry.empty())
      {
        this->Internals->CachedOptionsEntries.emplace_back(
          cachedGeometry, "", "", "cached options");
        this->Internals->UpdateOptions(
          { this->Internals->CachedOptionsEntries, this->Internals->ConfigOptionsEntries,
            this->Internals->StatefileOptionsEntries, this->Internals->CLIOptionsEntries,
            this->Internals->ImperativeConfigOptionsEntries },
          { "" }, true);
      }
    }

    this->Internals->ApplyPositionAndResolution();
    this->AddCommands();
    this->Internals->UpdateBindings({ "" });
  }

  this->Internals->ApplyOptionsToEngine();
  f3d::log::debug("Engine configured");

  // Restore explicit statefile file groups first, so command-line input files append after them
  int statefileCurrentGroup = 0;
  if (statefileFileGroups.has_value())
  {
    this->Internals->FilesGroups = statefileFileGroups->Groups;
    statefileCurrentGroup = statefileFileGroups->Current;
  }

  // Add all input files
  for (auto& file : inputFiles)
  {
    this->AddFile(file == F3D_PIPED ? fs::path(file) : f3d::utils::collapsePath(file));
  }

  // Load a file, the statefile current group when one was restored
  if (statefileFileGroups.has_value())
  {
    const int size = static_cast<int>(this->Internals->FilesGroups.size());
    this->LoadFileGroup(
      statefileCurrentGroup >= 0 && statefileCurrentGroup < size ? statefileCurrentGroup : 0);
  }
  else
  {
    this->LoadFileGroup();
  }

  this->Internals->ConsumeStatefileCameraOptions();

  // Save a statefile if requested
  if (!this->Internals->AppOptions.SaveStatefile.empty())
  {
    if (!this->Internals->AppOptions.NoRender)
    {
      // Render once so that the camera is finalized before saving the state
      this->Internals->Engine->getWindow().render();
    }
    this->SaveStatefile(this->Internals->AppOptions.SaveStatefile);
  }

  if (!this->Internals->AppOptions.NoRender)
  {
    this->Internals->ApplyPositionAndResolution();
    // Apply the statefile window size and position, unless the user explicitly set
    // --resolution/--position: those take precedence and were already applied by
    // ApplyPositionAndResolution
    const bool explicitResolution = std::ranges::any_of(this->Internals->CLIOptionsEntries,
      [](const F3DOptionsTools::OptionsEntry& entry)
      { return std::get<0>(entry).contains("resolution"); });
    if (statefileWindowSize.has_value() && !explicitResolution)
    {
      this->Internals->Engine->getWindow().setSize(
        statefileWindowSize->first, statefileWindowSize->second);
      f3d::log::debug("Window size set to ", statefileWindowSize->first, "x",
        statefileWindowSize->second, " from statefile");
    }

    const bool explicitPosition = std::ranges::any_of(this->Internals->CLIOptionsEntries,
      [](const F3DOptionsTools::OptionsEntry& entry)
      { return std::get<0>(entry).contains("position"); });
    if (statefileWindowPosition.has_value() && !explicitPosition)
    {
      this->Internals->Engine->getWindow().setPosition(
        statefileWindowPosition->first, statefileWindowPosition->second);
      f3d::log::debug("Window position set to ", statefileWindowPosition->first, ",",
        statefileWindowPosition->second, " from statefile");
    }
    f3d::window& window = this->Internals->Engine->getWindow();
    f3d::interactor& interactor = this->Internals->Engine->getInteractor();

    // Print bindings list and exits if needed
    if (this->Internals->AppOptions.BindingsList)
    {
      f3d::log::info("Bindings:");
      for (const std::string& group : interactor.getBindGroups())
      {
        f3d::log::info(" ", group, ":");
        for (const f3d::interaction_bind_t& bind : interactor.getBindsForGroup(group))
        {
          // XXX: Formatting could be improved here
          auto [doc, val] = interactor.getBindingDocumentation(bind);
          F3DOptionsTools::PrintHelpPair(bind.format(), doc, 12);
        }
        f3d::log::info("");
      }
      throw F3DExNoProcess("bindings list requested");
    }

    // Process Command Script file
    const fs::path commandScriptFile =
      f3d::utils::collapsePath(this->Internals->AppOptions.CommandScriptFile);
    if (!commandScriptFile.empty())
    {
      std::ifstream scriptFile(commandScriptFile);
      if (scriptFile.is_open())
      {
        std::string command;
        while (std::getline(scriptFile, command))
        {
          if (!command.empty())
          {
            // XXX: No need to catch interactor::command_runtime_exception
            // as neither libf3d nor F3D has command that can trigger it
            if (!interactor.triggerCommand(command))
            {
              f3d::log::error("Error in command script, stopping script execution");
              break;
            }
          }
        }
        scriptFile.close();
      }
      else
      {
        f3d::log::error("Unable to open command script file");
        return EXIT_FAILURE;
      }
    }

    // Play recording if any
    const fs::path interactionTestPlayFile =
      f3d::utils::collapsePath(this->Internals->AppOptions.InteractionTestPlayFile);
    if (!interactionTestPlayFile.empty())
    {
      // For better testing, render once before the interaction
      window.render();
      if (!interactor.playInteraction(interactionTestPlayFile, deltaTime))
      {
        return EXIT_FAILURE;
      }
    }

    // Start recording if needed
    const fs::path interactionTestRecordFile =
      f3d::utils::collapsePath(this->Internals->AppOptions.InteractionTestRecordFile);
    if (!interactionTestRecordFile.empty())
    {
      if (!interactor.recordInteraction(interactionTestRecordFile))
      {
        return EXIT_FAILURE;
      }
    }

    const std::optional<std::string> noDataForceRender =
      f3d::utils::getEnv("CTEST_F3D_NO_DATA_FORCE_RENDER");

    const f3d::utils::string_template outputTemplate = this->Internals->prepareFilenameTemplate(
      f3d::utils::collapsePath(this->Internals->AppOptions.Output));

    const fs::path reference = f3d::utils::collapsePath(this->Internals->AppOptions.Reference);
    // Render and compare with file if needed
    if (!reference.empty())
    {
      if (this->Internals->LoadedFiles.empty() && !noDataForceRender.has_value())
      {
        f3d::log::error("No file loaded, no rendering performed");
        return EXIT_FAILURE;
      }
      const fs::path output = this->Internals->finalizeFilenameTemplate(outputTemplate);
      try
      {
        if (!fs::exists(reference))
        {
          if (output.empty())
          {
            f3d::log::error("Reference image ", reference,
              " does not exist, use the output option to output current rendering into an image "
              "file.\n");
          }
          else
          {
            try
            {
              window.renderToImage(this->Internals->AppOptions.NoBackground).save(output);
            }
            catch (const f3d::image::write_exception& ex)
            {
              f3d::log::error("Could not write output: ", ex.what());
              return EXIT_FAILURE;
            }

            f3d::log::error("Reference image ", reference,
              " does not exist, current rendering has been outputted to ", output, ".\n");
          }
          return EXIT_FAILURE;
        }
      }
      catch (const fs::filesystem_error& ex)
      {
        f3d::log::error("Error reading reference image: ", ex.what());
        return EXIT_FAILURE;
      }

      const f3d::image img = window.renderToImage(this->Internals->AppOptions.NoBackground);
      const f3d::image ref(reference);
      const f3d::image diff;
      const double error = img.compare(ref);
      const double& threshold = this->Internals->AppOptions.RefThreshold;
      if (error > threshold)
      {
        if (output.empty())
        {
          f3d::log::error("Use the --output option to be able to output current rendering and diff "
                          "images into files.\n");
        }
        else
        {
          f3d::log::error("Current rendering difference with reference image: ", error,
            " is higher than the threshold of ", threshold, ".\n");

          try
          {
            img.save(output);
          }
          catch (const f3d::image::write_exception& ex)
          {
            f3d::log::error("Could not write output: ", ex.what());
            return EXIT_FAILURE;
          }
        }
        return EXIT_FAILURE;
      }
      else
      {
        f3d::log::info("Image comparison success with an error difference of: ", error);
      }

      if (this->Internals->FilesGroups.size() > 1)
      {
        f3d::log::warn("Image comparison was performed using a single 3D file, other provided "
                       "3D files were ignored.");
      }
    }
    // Render to file if needed
    else if (!this->Internals->AppOptions.Output.empty())
    {
      if (this->Internals->LoadedFiles.empty() && !noDataForceRender.has_value())
      {
        f3d::log::error("No files loaded, no rendering performed");
        return EXIT_FAILURE;
      }

      if (outputTemplate.hasVariable(std::regex("frame(:.*)?")))
      {
        f3d::animation& anim = this->Internals->Engine->getScene().getAnimation();

        const auto [minTime, maxTime] = anim.getTimeRange();

        const double startTime = this->Internals->AppOptions.AnimationTime.value_or(minTime);
        const double endTime = maxTime;
        const double duration = endTime - startTime;
        const int count = duration > 0
          ? static_cast<int>(std::ceil(duration * this->Internals->AppOptions.FrameRate)) + 1
          : 1;

        if (count == 1)
        {
          f3d::log::warn("No animation available or animation has zero duration, outputting single "
                         "frame");
        }

        const double timeStep = 1.0 / this->Internals->AppOptions.FrameRate;

        f3d::log::info(
          "Saving ", count, " animation frame(s) from time ", startTime, " to ", endTime);

        for (int frame = 0; frame < count; ++frame)
        {
          const double currentTime = startTime + frame * timeStep;
          anim.loadTime(currentTime);

          if (!this->Internals->renderAndSave(window, outputTemplate, renderToStdout, frame))
          {
            return EXIT_FAILURE;
          }
        }

        f3d::log::info("Saved ", count, " animation frame(s)");
      }
      else
      {
        if (!this->Internals->renderAndSave(window, outputTemplate, renderToStdout))
        {
          return EXIT_FAILURE;
        }
      }

      if (this->Internals->FilesGroups.size() > 1)
      {
        f3d::log::warn("An output image was saved using a single 3D file, other provided 3D "
                       "files were ignored.");
      }
    }
    else if (!this->Internals->AppOptions.OutputVideo.empty())
    {
#ifndef F3D_MODULE_FFMPEG
      f3d::log::error(
        "Video output is not supported in this build of F3D, please rebuild with FFMPEG support");
      return EXIT_FAILURE;
#else
      if (this->Internals->LoadedFiles.empty() && !noDataForceRender.has_value())
      {
        f3d::log::error("No files loaded, no rendering performed");
        return EXIT_FAILURE;
      }

      f3d::video_encoder::params encoderParams = {
        .Width = window.getWidth(),
        .Height = window.getHeight(),
        .FrameRate = this->Internals->AppOptions.FrameRate,
        .Bitrate = this->Internals->AppOptions.VideoBitrate,
        .LowLatency = this->Internals->AppOptions.VideoLowLatency,
      };

      if (!this->Internals->AppOptions.VideoEncoder.empty())
      {
        encoderParams.Codec = f3d::video_encoder::codec::EXPLICIT;
        encoderParams.ExplicitCodecName = this->Internals->AppOptions.VideoEncoder;
      }

      std::shared_ptr<f3d::video_encoder> encoder;

      try
      {
        encoder = f3d::video_encoder::create(encoderParams);
      }
      catch (const f3d::video_encoder::codec_exception& e)
      {
        f3d::log::error("Failed to create video encoder: ", e.what());
        return EXIT_FAILURE;
      }

      std::ofstream outputFile;
      std::ostream& stream = renderToStdout ? std::cout : outputFile;

      if (!renderToStdout)
      {
        outputFile.open(this->Internals->AppOptions.OutputVideo, std::ios::binary);
        if (!outputFile.is_open())
        {
          f3d::log::error(
            "Could not open output video file: ", this->Internals->AppOptions.OutputVideo);
          return EXIT_FAILURE;
        }
      }

      encoder->listen(
        [&](const std::shared_ptr<f3d::video_packet>& packet)
        {
          stream.write(
            reinterpret_cast<const char*>(packet->getPacketData()), packet->getPacketSize());
          f3d::log::debug("Video packet received, size: ", packet->getPacketSize());
        });

      f3d::animation& anim = this->Internals->Engine->getScene().getAnimation();
      const auto [minTime, maxTime] = anim.getTimeRange();

      const double startTime = this->Internals->AppOptions.AnimationTime.value_or(minTime);
      const double endTime = maxTime;
      const double duration = endTime - startTime;
      const int count = duration > 0
        ? static_cast<int>(std::ceil(duration * this->Internals->AppOptions.FrameRate)) + 1
        : 1;

      if (count == 1)
      {
        f3d::log::warn("No animation available or animation has zero duration, outputting single "
                       "frame");
      }

      const double timeStep = 1.0 / this->Internals->AppOptions.FrameRate;

      f3d::log::info(
        "Saving ", count, " animation frame(s) from time ", startTime, " to ", endTime);

      for (int frame = 0; frame < count; ++frame)
      {
        const double currentTime = startTime + frame * timeStep;
        anim.loadTime(currentTime);

        window.render();

        auto videoFrame = window.getVideoFrame();
        videoFrame->setTimestamp(frame);

        while (!encoder->submit(videoFrame))
        {
          // If submit returns false, it's not an error, it means the encoder is not
          // ready to accept a new frame yet, so we wait a bit.
          // LCOV_EXCL_START Not deterministic so we cannot cover it in the CI
          std::this_thread::sleep_for(std::chrono::milliseconds(10));
          // LCOV_EXCL_STOP
        }
      }

      encoder->flush();

      f3d::log::info("Saved ", count, " animation frame(s)");

      if (this->Internals->FilesGroups.size() > 1)
      {
        f3d::log::warn("An output video was saved using a single 3D file, other provided 3D "
                       "files were ignored.");
      }
#endif
    }
    // Start interaction
    else
    {
      if (this->Internals->Engine->getWindow().isOffscreen())
      {
        f3d::log::warn(
          "You are using an offscreen configuration, interactive rendering is disabled");
        return EXIT_SUCCESS;
      }
      else
      {
        // Create the event loop repeating timer
        window.render();

        // gracefully exits if SIGTERM or SIGINT is send to F3D
        GlobalInteractor = &interactor;
        std::signal(SIGTERM, F3DInternals::SigCallback);
        std::signal(SIGINT, F3DInternals::SigCallback);

        this->Internals->RecordWindowGeometry();

        interactor.setEventLoopUserCallback([this](f3d::interactor_state_t) { this->EventLoop(); });
        interactor.start(deltaTime);
        if (!this->Internals->AppOptions.NoCache)
        {
          this->Internals->CacheWindowGeometry();
        }
      }
    }
  }
  return EXIT_SUCCESS;
}

//----------------------------------------------------------------------------
void F3DStarter::LoadFileGroup(int index, bool relativeIndex, bool forceClear)
{
  int groupIndex = this->Internals->CurrentFilesGroupIndex;
  if (relativeIndex)
  {
    groupIndex += index;
  }
  else
  {
    groupIndex = index;
  }

  // Compute a modulo to ensure 0 < groupIndex < size
  // XXX Do not work if groupIndex + size < 0
  const int size = static_cast<int>(this->Internals->FilesGroups.size());
  if (size != 0)
  {
    groupIndex = (groupIndex + size) % size;
  }
  else
  {
    groupIndex = -1;
  }

  if (groupIndex >= 0)
  {
    // Clear only if we change the group to load
    const bool clear = forceClear ? true : this->Internals->CurrentFilesGroupIndex != groupIndex;
    this->Internals->CurrentFilesGroupIndex = groupIndex;

    // Create a nice looking group index eg: "(1/5)"
    // XXX: Each group contains at least one path
    const std::string groupIdx = "(" + std::to_string(groupIndex + 1) + "/" +
      std::to_string(this->Internals->FilesGroups.size()) + ")";
    this->LoadFileGroupInternal(this->Internals->FilesGroups[groupIndex].second, clear, groupIdx);

    if (this->Internals->AppOptions.RemoveEmptyFileGroups && this->Internals->LoadedFiles.empty())
    {
      this->Internals->FilesGroups.erase(
        this->Internals->FilesGroups.begin() + this->Internals->CurrentFilesGroupIndex);
      this->LoadRelativeFileGroup(0, false, true);
    }
  }
  else
  {
    this->Internals->CurrentFilesGroupIndex = groupIndex;
    this->LoadFileGroupInternal(std::vector<fs::path>{}, true, "");
  }
}

//----------------------------------------------------------------------------
void F3DStarter::LoadFileGroupInternal(
  const std::vector<fs::path>& paths, bool clear, const std::string& groupIdx)
{
  // Make sure the animation is stopped before trying to load any file
  if (!this->Internals->AppOptions.NoRender)
  {
    this->Internals->Engine->getScene().getAnimation().stop();
  }

  f3d::log::debug("========== Loading 3D files ==========");

  // Recover current options from the engine
  f3d::options& dynamicOptions = this->Internals->Engine->getOptions();

  // reset forced options to avoid logging noise
  dynamicOptions.ui.drop_zone.enable = false;
  dynamicOptions.ui.filename_info = "";

  // Detect interactively changed options and store them into the dynamic options dict
  // options names are shared between options instance
  F3DOptionsTools::OptionsDict dynamicOptionsDict;
  const std::vector<std::string> optionNames = dynamicOptions.getAllNames();
  std::vector<std::string> resets;
  for (const auto& name : optionNames)
  {
    if (!dynamicOptions.isSame(this->Internals->LibOptions, name))
    {
      if (!dynamicOptions.hasValue(name))
      {
        // If a dynamic option has been changed and does not have value, it means it was reset using
        // the command line reset it using the dedicated syntax
        resets.push_back(name);
      }
      else
      {
        // No need for a try/catch block here, this call cannot trigger
        // an exception with current code path
        dynamicOptionsDict[name] = dynamicOptions.getAsString(name);
      }
    }
  }
  dynamicOptionsDict["reset"] = resets;

  // Detect interactively changed verbose level and add it to dynamic options
  const f3d::log::VerboseLevel currentVerboseLevel = f3d::log::getVerboseLevel();
  const std::string currentVerboseLevelString =
    F3DInternals::GetVerboseLevelString(currentVerboseLevel);
  if (currentVerboseLevelString != this->Internals->AppOptions.VerboseLevel)
  {
    dynamicOptionsDict["verbose"] = currentVerboseLevelString;
  }

  // Add the dynamicOptionsDict into the entries, which grows over time if option keep changing and
  // files keep being loaded
  this->Internals->DynamicOptionsEntries.emplace_back(
    dynamicOptionsDict, "", "", "dynamic options");

  // Recover file information
  f3d::scene& scene = this->Internals->Engine->getScene();
  bool unsupported = false;

  std::vector<fs::path> localPaths;

#if F3D_MODULE_DMON
  // In the main thread, we only need to guard writing
  const std::scoped_lock lock(this->Internals->FilesToWatchMutex);
#endif

  if (clear)
  {
    scene.clear();
    this->Internals->LoadedFiles.clear();
    this->Internals->FilesToWatch.clear();
  }

  if (paths.empty())
  {
    // Update options even when there is no file
    // as imperative options should override dynamic option even in that case
    this->Internals->UpdateOptions(
      { this->Internals->CachedOptionsEntries, this->Internals->ConfigOptionsEntries,
        this->Internals->StatefileOptionsEntries, this->Internals->CLIOptionsEntries,
        this->Internals->RuntimeStatefileOptionsEntries, this->Internals->DynamicOptionsEntries,
        this->Internals->ImperativeConfigOptionsEntries },
      { "" }, false);
    this->Internals->ApplyOptionsToEngine();
    f3d::log::debug("No files to load provided");
  }
  else
  {
    // Update app and libf3d options based on config entries, selecting block using the input file
    // cached < config < statefile < cli < runtime statefile < dynamic
    // A statefile loaded interactively (runtime statefile) applies above the command line, like a
    // dynamic option change, so it is not overridden by the now stale launch options. A statefile
    // loaded at startup stays below the command line so explicit launch options win.
    // Options must be updated before checking the supported files in order to load plugins
    std::vector<fs::path> configPaths = this->Internals->LoadedFiles;
    std::ranges::copy(paths, std::back_inserter(configPaths));
    this->Internals->UpdateOptions(
      { this->Internals->CachedOptionsEntries, this->Internals->ConfigOptionsEntries,
        this->Internals->StatefileOptionsEntries, this->Internals->CLIOptionsEntries,
        this->Internals->RuntimeStatefileOptionsEntries, this->Internals->DynamicOptionsEntries,
        this->Internals->ImperativeConfigOptionsEntries },
      configPaths, false);
    this->Internals->UpdateBindings(configPaths);

    this->Internals->ApplyOptionsToEngine();

    f3d::log::debug("Checking files:");
    for (const fs::path& tmpPath : paths)
    {
      if (std::ranges::find(this->Internals->LoadedFiles, tmpPath) ==
        this->Internals->LoadedFiles.end())
      {
        if (tmpPath == F3D_PIPED)
        {
          // When piping, skip watch and file checks
          localPaths.emplace_back(tmpPath);
          continue;
        }

        // Always add actual files to the watch set
        if (this->Internals->AppOptions.Watch)
        {
          this->Internals->FilesToWatch.insert(tmpPath);
        }

        try
        {
          const f3d::file_availability availability = scene.supports(tmpPath);
          if (!fs::exists(tmpPath))
          {
            f3d::log::error(tmpPath.string(), " does not exist");
          }
          else if (availability == f3d::file_availability::SUPPORTED)
          {
            // Check the size of the file before loading it
            static constexpr int BYTES_IN_MIB = 1048576;
            if (this->Internals->AppOptions.MaxSize.has_value() &&
              fs::file_size(tmpPath) >
                static_cast<std::uintmax_t>(
                  this->Internals->AppOptions.MaxSize.value() * BYTES_IN_MIB))
            {
              f3d::log::info(tmpPath.string(), " skipped, file is bigger than max size");
            }
            else
            {
              localPaths.emplace_back(tmpPath);
            }
          }
          else if (availability == f3d::file_availability::UNSUPPORTED_EXTENSION)
          {
            auto forceReader = this->Internals->LibOptions.scene.force_reader;
            if (forceReader)
            {
              f3d::log::warn("Forced reader ", *forceReader, " doesn't exist");
            }
            else
            {
              f3d::log::warn(tmpPath.string(),
                " is of an unknown format, use "
                "--force-reader to select a specific reader");
            }
            unsupported = true;
          }
          else if (availability == f3d::file_availability::UNSUPPORTED_CONTENT)
          {
            auto forceReader = this->Internals->LibOptions.scene.force_reader;
            if (forceReader)
            {
              f3d::log::warn(tmpPath.string(),
                " contains unsupported contents for "
                "a selected forced reader ",
                *forceReader, ", use --skip-content-check to try reading it anyway");
            }
            else
            {
              f3d::log::warn(tmpPath.string(),
                " contains unsupported contents, use "
                "--skip-content-check to try reading it anyway or --force-reader to select a "
                "specific reader");
            }
            unsupported = true;
          }
        }
        catch (const fs::filesystem_error& ex)
        {
          // Unreachable
          f3d::log::error("Error loading file: ", ex.what());
        }
      }
    }

    if (!localPaths.empty())
    {
      auto cinIt = std::ranges::find(localPaths, F3D_PIPED);
      if (cinIt != localPaths.end())
      {
        // Remove cin from path
        localPaths.erase(cinIt);

        if (this->Internals->PipedBuffer.empty())
        {
          this->Internals->PipedBuffer.clear();
          std::size_t readLength = 1024;
          std::size_t readSize = 0;

          std::istream& is = std::cin;
          SET_STDIN_BINARY_MODE();

          // Read input stream into a buffer
          // this can make f3d hang until an input stream is provided
          while (is)
          {
            // Increase size as needed
            this->Internals->PipedBuffer.resize(this->Internals->PipedBuffer.size() + readLength);

            // Read only what is needed
            is.read(
              reinterpret_cast<char*>(this->Internals->PipedBuffer.data()) + readSize, readLength);

            // Recover size of what was read
            readSize += is.gcount();

            // Multiple size of read by 2 and start again
            readLength *= 2;
          }

          this->Internals->PipedBuffer.resize(readSize);
        }

        try
        {
          // Add buffer to the scene
          scene.add(this->Internals->PipedBuffer.data(), this->Internals->PipedBuffer.size());
          this->Internals->LoadedFiles.emplace_back(F3D_PIPED);
        }
        catch (const f3d::scene::load_failure_exception& ex)
        {
          f3d::log::error("Input stream could not be loaded: ", ex.what());
        }
      }

      if (!localPaths.empty())
      {
        try
        {
          // Add files to the scene
          scene.add(localPaths);

          if (this->Internals->AppOptions.AnimationTime.has_value())
          {
            f3d::log::debug(
              "Loading animation time: ", this->Internals->AppOptions.AnimationTime.value());
            scene.getAnimation().loadTime(this->Internals->AppOptions.AnimationTime.value());
          }

          // Update loaded files
          std::ranges::copy(localPaths, std::back_inserter(this->Internals->LoadedFiles));
        }
        catch (const f3d::scene::load_failure_exception& ex)
        {
          f3d::log::error("Some of these files could not be loaded: ", ex.what());
          for (const fs::path& tmpPath : localPaths)
          {
            f3d::log::error("  ", tmpPath.string());
          }
        }
      }
    }
  }

  std::string filenameInfo;
  if (!this->Internals->LoadedFiles.empty())
  {
    // Scene is not empty, create a filename info like this:
    // "(1/5) cow.vtp + N [+UNSUPPORTED]"
    filenameInfo = groupIdx + " " + this->Internals->LoadedFiles.at(0).filename().string();
    if (this->Internals->LoadedFiles.size() > 1)
    {
      filenameInfo += " +" + std::to_string(this->Internals->LoadedFiles.size() - 1);
    }
    if (unsupported)
    {
      filenameInfo += " [+UNSUPPORTED]";
    }
  }
  else if (!groupIdx.empty())
  {
    // Scene is empty but groupIdx were not, create a filename info like this:
    // "(1/5) [EMPTY]"
    filenameInfo = groupIdx + " [EMPTY]";
  }

#if F3D_MODULE_DMON
  // Update dmon watch logic
  if (this->Internals->AppOptions.Watch)
  {
    // Recover all parents paths in a set
    const std::set<fs::path> parentPaths = F3DInternals::ParentPaths(this->Internals->FilesToWatch);

    // Unwatch and erase paths that should not be watched anymore
    for (auto it = this->Internals->FolderWatchIds.begin();
      it != this->Internals->FolderWatchIds.end();)
    {
      const fs::path& path = it->first;
      const dmon_watch_id& dmonId = it->second;
      if (dmonId.id > 0 && parentPaths.count(path) == 0)
      {
        f3d::log::debug("Stopped watching: ", path.string());
        dmon_unwatch(dmonId);
        it = this->Internals->FolderWatchIds.erase(it);
      }
      else
      {
        it++;
      }
    }

    // Watch any not yet watched paths
    for (const auto& parentPath : parentPaths)
    {
      if (this->Internals->FolderWatchIds.count(parentPath) == 0)
      {
        f3d::log::debug("Started watching: ", parentPath.string());
        this->Internals->FolderWatchIds.emplace(parentPath,
          dmon_watch(parentPath.string().c_str(), &F3DInternals::dmonFolderChanged, 0, this));
      }
    }
  }
#endif

  if (!this->Internals->AppOptions.NoRender)
  {
    if (!filenameInfo.empty())
    {
      this->Internals->Engine->getWindow().setWindowName(filenameInfo + " - " + F3D::AppName);
    }

    if (dynamicOptions.scene.camera.index.has_value())
    {
      // Camera is setup by importer, save its configuration as default
      this->Internals->Engine->getWindow().getCamera().setCurrentAsDefault();
    }
    else
    {
      // Setup the camera according to options
      this->Internals->SetupCamera(this->Internals->AppOptions.CamConf);
    }
  }

  // XXX: Here we potentially override user set libf3d options
  // but there is no way to detect if an option has been set
  // by the user or not.
  f3d::options& options = this->Internals->Engine->getOptions();
  options.ui.drop_zone.enable = options.ui.drop_zone.show_logo =
    this->Internals->LoadedFiles.empty();
  options.ui.filename_info = filenameInfo;
}

//----------------------------------------------------------------------------
void F3DStarter::Render()
{
  f3d::log::debug("========== Rendering ==========");
  this->Internals->Engine->getWindow().render();
  f3d::log::debug("Render done");
}

//----------------------------------------------------------------------------
f3d::image F3DStarter::TakeScreenshot(bool minimal)
{
  f3d::options& options = this->Internals->Engine->getOptions();
  const f3d::options optionsCopy = options;

  bool noBackground = this->Internals->AppOptions.NoBackground;
  if (minimal)
  {
    options.ui.scalar_bar = false;
    options.ui.cheatsheet = false;
    options.ui.console = false;
    options.ui.filename = false;
    options.ui.fps = false;
    options.ui.metadata = false;
    options.ui.animation_progress = "none";
    options.ui.axis = false;
    options.render.grid.enable = false;
    noBackground = true;
  }

  f3d::image img = this->Internals->Engine->getWindow().renderToImage(noBackground);
  this->Internals->Engine->setOptions(optionsCopy);
  options.render.light.intensity *= 5;
  this->Render();
  this->Internals->Engine->setOptions(optionsCopy);
  this->Render();
  return img;
}

//----------------------------------------------------------------------------
void F3DStarter::SaveScreenshot(const std::string& filenameTemplate, bool minimal)
{
  fs::path path;
  try
  {
    const fs::path dir = F3DSystemTools::GetUserScreenshotDirectory();
    path = this->Internals->finalizeFilenameTemplate(
      this->Internals->prepareFilenameTemplate(f3d::utils::collapsePath(filenameTemplate, dir)));
    fs::create_directories(path.parent_path());
    f3d::log::info("saving screenshot to " + path.string());
  }
  catch (const fs::filesystem_error& ex)
  {
    f3d::log::error("Error recovering screenshot path: ", ex.what());
    return;
  }

  f3d::image img = this->TakeScreenshot(minimal);
  this->Internals->addOutputImageMetadata(img);
  img.save(path, f3d::image::SaveFormat::PNG);
}

//----------------------------------------------------------------------------
void F3DStarter::SaveStatefile(const std::string& filenameTemplate)
{
  if (filenameTemplate.empty())
  {
#if F3D_MODULE_TINYFILEDIALOGS
    // No location provided: let the user pick one with a file dialog
    std::optional<std::string> file = f3d::utils::getEnv("CTEST_SAVE_STATEFILE_DIALOG_FILE");
    if (!file.has_value())
    {
      // LCOV_EXCL_START We cannot test dialogs in the CI
      const char* pattern = "*.json";
      const char* ptr =
        tinyfd_saveFileDialog("Save Statefile", "f3d_state.json", 1, &pattern, "Statefiles");
      if (ptr)
      {
        file = ptr;
      }
      // LCOV_EXCL_STOP
    }
    if (file.has_value() && !file.value().empty())
    {
      // Ensure a .json extension, the dialog may return a name typed without one
      fs::path path = file.value();
      if (path.extension() != ".json")
      {
        path += ".json";
      }
      this->SaveStatefile(path.string());
    }
    return;
#else
    f3d::log::error(
      "File dialog is not available, F3D was built without the tinyfiledialogs module");
    return;
#endif
  }

  if (filenameTemplate == F3D_PIPED)
  {
    // Write the statefile to the standard output, with absolute file group paths
    std::cout << this->Internals->AugmentStatefileContent(
                   this->Internals->Engine->dump().toString(), {})
              << "\n";
    return;
  }

  const f3d::utils::string_template statefileTemplate =
    this->Internals->prepareFilenameTemplate(f3d::utils::collapsePath(filenameTemplate));
  const fs::path statefilePath = this->Internals->finalizeFilenameTemplate(statefileTemplate);
  try
  {
    if (!statefilePath.parent_path().empty())
    {
      fs::create_directories(statefilePath.parent_path());
    }
    this->Internals->Engine->dump().toFile(statefilePath);

    // Read the libf3d statefile back to add the app file groups (including the ones not currently
    // loaded), storing their paths relative to the statefile like libf3d does
    std::ifstream readStream(statefilePath);
    const std::string content{ std::istreambuf_iterator<char>(readStream),
      std::istreambuf_iterator<char>() };
    readStream.close();
    std::ofstream writeStream(statefilePath);
    writeStream << this->Internals->AugmentStatefileContent(content, statefilePath.parent_path())
                << "\n";

    f3d::log::info("Statefile saved to ", statefilePath.string());
  }
  catch (const f3d::engine::statefile_exception& ex)
  {
    f3d::log::error("Could not save statefile: ", ex.what());
  }
  catch (const fs::filesystem_error& ex)
  {
    f3d::log::error("Could not save statefile: ", ex.what());
  }
}

//----------------------------------------------------------------------------
void F3DStarter::SaveStatefileToClipboard()
{
  try
  {
    // Absolute file group paths since the clipboard has no associated directory
    const f3d::engine::state state = f3d::engine::state::fromString(
      this->Internals->AugmentStatefileContent(this->Internals->Engine->dump().toString(), {}));
    state.toClipboard();
    f3d::log::info("Statefile copied to the clipboard");
  }
  // LCOV_EXCL_START Cannot test clipboard failure in the CI
  catch (const f3d::engine::statefile_exception& ex)
  {
    f3d::log::error(ex.what());
  }
  // LCOV_EXCL_STOP
}

//----------------------------------------------------------------------------
void F3DStarter::LoadStatefile(const std::string& source)
{
  if (source.empty())
  {
#if F3D_MODULE_TINYFILEDIALOGS
    // No location provided: let the user pick one with a file dialog
    std::optional<std::string> file = f3d::utils::getEnv("CTEST_LOAD_STATEFILE_DIALOG_FILE");
    if (!file.has_value())
    {
      // LCOV_EXCL_START We cannot test dialogs in the CI
#ifdef __APPLE__
      // For some reason, tinyfiledialog requires public.json type identifier
      // The prepended `*.` is stripped by tinyfiledialog on macOS
      const char* pattern = "*.public.json";
#else
      const char* pattern = "*.json";
#endif
      const char* ptr =
        tinyfd_openFileDialog("Load Statefile", nullptr, 1, &pattern, "Statefiles", false);
      if (ptr)
      {
        file = ptr;
      }
      // LCOV_EXCL_STOP
    }
    if (file.has_value() && !file.value().empty())
    {
      this->LoadStatefile(file.value());
    }
    return;
#else
    f3d::log::error(
      "File dialog is not available, F3D was built without the tinyfiledialogs module");
    return;
#endif
  }

  // Resolve template variables ({model}, {date}, ...) like the save path does, so that the same
  // --statefile-filename works for both saving and loading. The `{n}` number resolves to the most
  // recent existing file (instead of the next free one as for saving), so loading picks up the last
  // saved statefile.
  std::string resolvedSource = source;
  if (source != F3D_PIPED)
  {
    const f3d::utils::string_template sourceTemplate =
      this->Internals->prepareFilenameTemplate(f3d::utils::collapsePath(source));
    resolvedSource =
      this->Internals->finalizeFilenameTemplate(sourceTemplate, std::nullopt, true).string();
  }

  F3DOptionsTools::OptionsDict statefileOptions;
  std::vector<std::string> statefileFiles;
  std::optional<StatefileFileGroups> statefileFileGroups;
  std::optional<std::pair<int, int>> statefileWindowSize;
  std::optional<std::pair<int, int>> statefileWindowPosition;
  if (!F3DInternals::ReadStatefileSource(resolvedSource, statefileOptions, statefileFiles,
        statefileFileGroups, statefileWindowSize, statefileWindowPosition))
  {
    return;
  }

  this->ApplyStatefile(statefileOptions, statefileFiles, statefileFileGroups, statefileWindowSize,
    statefileWindowPosition);
  f3d::log::info("Statefile loaded from ", resolvedSource);
}

//----------------------------------------------------------------------------
void F3DStarter::LoadStatefileFromClipboard()
{
  F3DOptionsTools::OptionsDict statefileOptions;
  std::vector<std::string> statefileFiles;
  std::optional<StatefileFileGroups> statefileFileGroups;
  std::optional<std::pair<int, int>> statefileWindowSize;
  std::optional<std::pair<int, int>> statefileWindowPosition;
  if (!F3DInternals::ReadStatefileFromClipboard(statefileOptions, statefileFiles,
        statefileFileGroups, statefileWindowSize, statefileWindowPosition))
  {
    // Unreachable with testing
    return;
  }

  this->ApplyStatefile(statefileOptions, statefileFiles, statefileFileGroups, statefileWindowSize,
    statefileWindowPosition);
  f3d::log::info("Statefile loaded from the clipboard");
}

//----------------------------------------------------------------------------
void F3DStarter::ApplyStatefile(const F3DOptionsTools::OptionsDict& statefileOptions,
  const std::vector<std::string>& statefileFiles,
  const std::optional<StatefileFileGroups>& statefileFileGroups,
  const std::optional<std::pair<int, int>>& statefileWindowSize,
  const std::optional<std::pair<int, int>>& statefileWindowPosition)
{
  this->Internals->ApplyOptionsToEngine();
  this->Internals->DynamicOptionsEntries.clear();

  if (statefileWindowSize.has_value() && !this->Internals->AppOptions.NoRender)
  {
    this->Internals->Engine->getWindow().setSize(
      statefileWindowSize->first, statefileWindowSize->second);
    f3d::log::debug("Window size set to ", statefileWindowSize->first, "x",
      statefileWindowSize->second, " from statefile");
  }

  if (statefileWindowPosition.has_value() && !this->Internals->AppOptions.NoRender)
  {
    this->Internals->Engine->getWindow().setPosition(
      statefileWindowPosition->first, statefileWindowPosition->second);
    f3d::log::debug("Window position set to ", statefileWindowPosition->first, ",",
      statefileWindowPosition->second, " from statefile");
  }

  // Apply the statefile options in a dedicated tier above the command line: loading a statefile
  // interactively behaves like setting these options dynamically, so it overrides the now stale
  // launch options instead of being overridden by them. Also drop any startup statefile options so
  // the interactive load is a clean, full replacement.
  this->Internals->StatefileOptionsEntries.clear();
  this->Internals->RuntimeStatefileOptionsEntries.clear();
  this->Internals->RuntimeStatefileOptionsEntries.emplace_back(
    statefileOptions, "", "", "statefile options");

  if (!this->Internals->AppOptions.NoRender)
  {
    this->Internals->Engine->getScene().getAnimation().stop();
  }

  this->Internals->FilesGroups.clear();
  if (statefileFileGroups.has_value())
  {
    // Restore the exact file group structure, including groups that were not loaded
    this->Internals->FilesGroups = statefileFileGroups->Groups;
    const int size = static_cast<int>(this->Internals->FilesGroups.size());
    int current = statefileFileGroups->Current;
    if (current < 0 || current >= size)
    {
      current = 0;
    }
    this->LoadFileGroup(current, false, true);
  }
  else
  {
    // Older or libf3d-only statefile without file groups: rebuild from the flat file list
    for (const std::string& file : statefileFiles)
    {
      this->AddFile(f3d::utils::collapsePath(file));
    }
    this->LoadFileGroup(0, false, true);
  }

  this->Internals->ConsumeStatefileCameraOptions();

  this->ResetWindowName();
}

//----------------------------------------------------------------------------
int F3DStarter::AddFile(const fs::path& path, bool quiet)
{
  try
  {
    fs::path tmpPath = path == F3D_PIPED ? path : fs::absolute(path);

    // If file is a directory, add files recursively
    if (fs::is_directory(tmpPath))
    {
      std::set<fs::path> sortedPaths;
      for (const auto& entry : fs::directory_iterator(tmpPath))
      {
        if (entry.is_regular_file() ||
          (this->Internals->AppOptions.RecursiveDirAdd && entry.is_directory()))
        {
          sortedPaths.insert(entry.path());
        }
      }
      for (const auto& entryPath : sortedPaths)
      {
        // Recursively add all files
        this->AddFile(entryPath, quiet);
      }
      return static_cast<int>(this->Internals->FilesGroups.size()) - 1;
    }
    else
    {
      // Compute a key to identify the group the file should go in
      const auto pathToGroupKey = [&]()
      {
        // XXX more multi-file mode may be added in the future
        std::string tmpPathString = tmpPath.string();
        if (!this->Internals->AppOptions.MultiFileRegex.empty())
        {
          const std::regex regex(this->Internals->AppOptions.MultiFileRegex);
          std::smatch match;
          if (std::regex_search(tmpPathString, match, regex))
          {
            // Replace captured groups with `*` so that, for example,
            // `"foo-part12.xyz"` matching `part(\d+)` becomes `"foo-part*.xyz"`
            std::stringstream groupKey;
            size_t j = 0;
            for (size_t i = 1; i <= regex.mark_count(); ++i)
            {
              if (match.length(i) &&                                 // skip empty
                match.position(i) >= static_cast<std::ptrdiff_t>(j)) // or nested groups
              {
                groupKey << tmpPathString.substr(j, match.position(i) - j) << "*";
                j = match.position(i) + match.length(i);
              }
            }
            groupKey << tmpPathString.substr(j);
            return groupKey.str();
          }
        }
        if (this->Internals->AppOptions.MultiFileMode == "all")
        {
          return std::string("");
        }
        if (this->Internals->AppOptions.MultiFileMode == "dir")
        {
          return tmpPath.parent_path().string();
        }
        return tmpPathString;
      };

      const std::string groupKey = pathToGroupKey();
      size_t groupIndex = 0;
      for (auto& [key, paths] : this->Internals->FilesGroups)
      {
        if (key == groupKey)
        {
          // Check if file has already been added
          if (std::ranges::find(paths, tmpPath) == paths.end())
          {
            paths.emplace_back(tmpPath);
          }
          return static_cast<int>(groupIndex);
        }
        ++groupIndex;
      }
      // Create new group if we haven't found one and returned already
      this->Internals->FilesGroups.emplace_back(groupKey, std::vector<fs::path>({ tmpPath }));
      return static_cast<int>(this->Internals->FilesGroups.size()) - 1;
    }
  }
  catch (const fs::filesystem_error& ex)
  {
    if (!quiet)
    {
      f3d::log::error("Error adding file: ", ex.what());
    }
    return -1;
  }
}

//----------------------------------------------------------------------------
bool F3DStarter::LoadRelativeFileGroup(int index, bool restoreCamera, bool forceClear)
{

  if (restoreCamera)
  {
    f3d::camera& cam = this->Internals->Engine->getWindow().getCamera();
    const auto camState = cam.getState();
    this->LoadFileGroup(index, true, forceClear);
    cam.setState(camState);
  }
  else
  {
    this->LoadFileGroup(index, true, forceClear);
  }

  this->Internals->Engine->getInteractor().requestRender();

  return true;
}

//----------------------------------------------------------------------------
void F3DStarter::EventLoop()
{
  this->Internals->RecordWindowGeometry();

  if (this->Internals->ReloadFileRequested)
  {
    this->LoadRelativeFileGroup(0, true, true);
    this->Internals->ReloadFileRequested = false;
    this->Internals->Engine->getInteractor().triggerNotification("File Group Reloaded");
  }
}

//----------------------------------------------------------------------------
void F3DStarter::ResetWindowName()
{
  f3d::window& window = this->Internals->Engine->getWindow();
  window.setWindowName(F3D::AppTitle).setIcon(F3DIcon, sizeof(F3DIcon));
}

//----------------------------------------------------------------------------
std::vector<std::string> F3DStarter::GetExtensions()
{
  std::vector<std::string> filters;
  for (const auto& info : f3d::engine::getReadersInfo())
  {
    for (const auto& ext : info.Extensions)
    {
#ifdef __APPLE__
      filters.push_back(ext);
#else
      filters.push_back("*." + ext);
#endif
    }
  }

  return filters;
}

//----------------------------------------------------------------------------
void F3DStarter::AddCommands()
{
  f3d::interactor& interactor = this->Internals->Engine->getInteractor();

  static const auto parse_optional_bool_flag =
    [](const std::vector<std::string>& args, std::string_view commandName, bool defaultValue)
  {
    if (args.empty())
    {
      return defaultValue;
    }
    if (args.size() != 1)
    {
      throw f3d::interactor::invalid_args_exception(std::string("Command: ") +
        std::string(commandName) + " takes at most 1 argument, got " + std::to_string(args.size()) +
        " arguments instead.");
    }
    // parsing_exception is caught within interactor implementation
    return f3d::options::parse<bool>(args[0]);
  };

  auto complFilesystem = [](const std::vector<std::string>& args)
  {
    std::vector<std::string> candidates;

    try
    {
      // Without args, explore the current directory with an empty pattern
      std::string filePattern = "";
      fs::path parentPath = fs::current_path();
      fs::path completionPath;
      fs::path completionParentPath;

      // With an arg, get the last one, recover its parent directory
      // and use its filename as pattern.
      // If the arg contains a completed path ending with a separator
      // then the filePattern is empty
      if (!args.empty())
      {
        completionPath = args.back();
        completionParentPath = completionPath.parent_path();
        filePattern = completionPath.filename().string();
        if (!completionParentPath.empty())
        {
          // collapsePath is needed for HOME support
          parentPath = f3d::utils::collapsePath(completionParentPath);
        }
      }

      if (fs::exists(parentPath))
      {
        std::vector<fs::path> dirContent;

        // Auto complete dot and dot-dot only if the pattern start with a dot
        if (!filePattern.empty() && filePattern[0] == '.')
        {
          dirContent.emplace_back(".");
          dirContent.emplace_back("..");
        }

        // Copy the directory content as paths
        const fs::directory_iterator iter(parentPath);
        std::transform(fs::begin(iter), fs::end(iter), std::back_inserter(dirContent),
          [&](const auto& entry) { return entry.path(); });

        // Recover supported extensions
        std::set<std::string> supportedExtensions;
        for (const auto& info : f3d::engine::getReadersInfo())
        {
          std::ranges::transform(info.Extensions,
            std::inserter(supportedExtensions, supportedExtensions.begin()),
            [&](const std::string& ext) { return "." + ext; });
        }

        const auto filenameStartsWithPattern = [&filePattern](std::string_view filename)
        {
#if defined(_WIN32) || defined(__APPLE__)
          // Windows and Linux filesystems are case-insensitive by default
          // Perform a case insensitive search
          if (filePattern.size() > filename.size())
          {
            return false;
          }

          return std::equal(filePattern.begin(), filePattern.end(), filename.begin(),
            [](char a, char b)
            {
              return std::tolower(static_cast<unsigned char>(a)) ==
                std::tolower(static_cast<unsigned char>(b));
            });
#else
          // Linux filesystems are typically case-sensitive
          // Perform a case sensitive search
          return filename.starts_with(filePattern);
#endif
        };

        for (const auto& path : dirContent)
        {
          // Select candidates that starts with filePattern
          if (filenameStartsWithPattern(path.filename().string()))
          {
            // filter out candidate files with the unsupported extensions
            if (fs::is_regular_file(path) &&
              supportedExtensions.find(path.extension().string()) == supportedExtensions.end())
            {
              continue;
            }

            // Keep the completionParentPath to avoid path normalization
            candidates.emplace_back((completionParentPath / path.filename()).string());
          }
        }
      }

      // Sort for output readability and test reproducibility
      std::ranges::sort(candidates);

      if (candidates.size() == 1 && fs::is_directory(candidates[0]))
      {
        // Single directory candidate, add a separator
        candidates[0] += fs::path::preferred_separator;
      }
    }
    catch (const fs::filesystem_error& ex)
    {
      f3d::log::error("Error completing a filesystem path: ", ex.what());
    }

    // Multi args, reconstruct the full candidates
    if (args.size() > 1)
    {
      std::vector<std::string> originalCandidates = candidates;
      candidates.clear();

      const std::vector<std::string> multiArgsCandidate;
      const std::string accum = std::accumulate(args.begin() + 1, args.end() - 1, args[0],
        [](const std::string& a, const std::string& b) { return a + " " + b; });
      std::ranges::transform(originalCandidates, std::back_inserter(candidates),
        [&](const auto& candidate) { return accum + " " + candidate; });
    }

    // On system using backward slash as separator, escape them
    if constexpr (fs::path::preferred_separator == '\\')
    {
      std::vector<std::string> originalCandidates = candidates;
      candidates.clear();

      std::ranges::transform(originalCandidates, std::back_inserter(candidates),
        [&](std::string candidate)
        {
          for (size_t i = 0; i < candidate.size(); i++)
          {
            if (candidate[i] == '\\')
            {
              candidate.insert(i, 1, '\\');
              i++;
            }
          }
          return candidate;
        });
    }

    return candidates;
  };

  interactor.addCommand("print_config_info",
    [this](const std::vector<std::string>&)
    {
      auto parsed = F3DConfigFileTools::ReadConfigFiles(this->Internals->UserConfig);
      F3DConfigFileTools::PrintConfigInfo(parsed.ConfigPaths);
    });

  interactor.addCommand(
    "remove_current_file_group",
    [this](const std::vector<std::string>&)
    {
      if (this->Internals->CurrentFilesGroupIndex >= 0)
      {
        if (!this->Internals->AppOptions.NoRender)
        {
          this->Internals->Engine->getScene().getAnimation().stop();
        }
        this->Internals->FilesGroups.erase(
          this->Internals->FilesGroups.begin() + this->Internals->CurrentFilesGroupIndex);
        this->LoadRelativeFileGroup(0, false, true);
      }
    },
    f3d::interactor::command_documentation_t{ "remove_current_file_group",
      "remove current file group and load the next file group if any" });

  interactor.addCommand(
    "remove_file_groups",
    [this](const std::vector<std::string>&)
    {
      if (!this->Internals->AppOptions.NoRender)
      {
        this->Internals->Engine->getScene().getAnimation().stop();
      }
      this->Internals->FilesGroups.clear();
      this->LoadFileGroup(0, false, true);
      this->ResetWindowName();
    },
    f3d::interactor::command_documentation_t{ "remove_file_groups", "remove all files" });

  interactor.addCommand(
    "load_previous_file_group",
    [this](const std::vector<std::string>& args)
    {
      this->LoadRelativeFileGroup(
        -1, parse_optional_bool_flag(args, "load_previous_file_group", false));
    },
    f3d::interactor::command_documentation_t{
      "load_previous_file_group [keep_camera]", "load the previous file or file group" });

  interactor.addCommand(
    "load_next_file_group",
    [this](const std::vector<std::string>& args)
    {
      this->LoadRelativeFileGroup(
        +1, parse_optional_bool_flag(args, "load_next_file_group", false));
    },
    f3d::interactor::command_documentation_t{
      "load_next_file_group [keep_camera]", "load the next file or file group" });

  interactor.addCommand(
    "reload_current_file_group",
    [this](const std::vector<std::string>&) { this->LoadRelativeFileGroup(0, true, true); },
    f3d::interactor::command_documentation_t{
      "reload_current_file_group", "reload the current file or file group" });

  interactor.addCommand(
    "add_current_directories",
    [this](const std::vector<std::string>&)
    {
      if (!this->Internals->LoadedFiles.empty())
      {
        for (const auto& parentPath : F3DInternals::ParentPaths(this->Internals->LoadedFiles))
        {
          this->AddFile(parentPath, true);
        }
        this->LoadRelativeFileGroup(0);
      }
    },
    f3d::interactor::command_documentation_t{
      "add_current_directories", "add all files from the current file or file group directories" });

  interactor.addCommand(
    "take_screenshot",
    [this](const std::vector<std::string>& args)
    {
      // XXX: Add a test for this one this can be reached with a non empty filename
      const std::string filename =
        args.empty() ? this->Internals->AppOptions.ScreenshotFilename : args[0];
      this->SaveScreenshot(filename);
    },
    f3d::interactor::command_documentation_t{ "take_screenshot [filename]",
      "take a screenshot into provided file or --screenshot-filename" },
    complFilesystem);

#if F3D_MODULE_CLIP
  interactor.addCommand(
    "take_screenshot_to_clipboard",
    [this](const std::vector<std::string>&)
    {
      this->TakeScreenshot(false).toClipboard();
      f3d::log::info("Screenshot copied to the clipboard");
    },
    f3d::interactor::command_documentation_t{
      "take_screenshot_to_clipboard", "copy a screenshot to the clipboard" });
#endif

  interactor.addCommand(
    "take_minimal_screenshot",
    [this](const std::vector<std::string>& args)
    {
      // XXX: Add a test for this one this can be reached with a non empty filename
      const std::string filename =
        args.empty() ? this->Internals->AppOptions.ScreenshotFilename : args[0];
      this->SaveScreenshot(filename, true);
    },
    f3d::interactor::command_documentation_t{ "take_minimal_screenshot [filename]",
      "take a minimal screenshot into provided file or --screenshot-filename" },
    complFilesystem);

#if F3D_MODULE_CLIP
  interactor.addCommand(
    "take_minimal_screenshot_to_clipboard",
    [this](const std::vector<std::string>&)
    {
      this->TakeScreenshot(true).toClipboard();
      f3d::log::info("Screenshot copied to the clipboard");
    },
    f3d::interactor::command_documentation_t{
      "take_minimal_screenshot_to_clipboard", "copy a minimal screenshot to the clipboard" });
#endif

  const auto statefileFilenameOrDefault = [this]()
  {
    const std::string& filename = this->Internals->AppOptions.StatefileFilename;
    return filename.empty() ? std::string("{app}/{model}_{n}.json") : filename;
  };

  // These replace the basic statefile commands from libf3d, to also handle the app file groups,
  // filename templating (--statefile-filename, `-` for standard streams) and file dialogs
  interactor.removeCommand("save_statefile");
  interactor.addCommand(
    "save_statefile", [this, statefileFilenameOrDefault](const std::vector<std::string>& args)
    { this->SaveStatefile(args.empty() ? statefileFilenameOrDefault() : args[0]); },
    f3d::interactor::command_documentation_t{ "save_statefile [filename]",
      "save the current state into provided file, --statefile-filename or a default filename, `-` "
      "for the standard output" },
    complFilesystem);

  interactor.addCommand(
    "save_statefile_dialog", [this](const std::vector<std::string>&) { this->SaveStatefile(""); },
    f3d::interactor::command_documentation_t{ "save_statefile_dialog",
      "save the current state into a file picked with a file dialog (requires the tinyfiledialogs "
      "module)" });

  interactor.removeCommand("load_statefile");
  interactor.addCommand(
    "load_statefile", [this, statefileFilenameOrDefault](const std::vector<std::string>& args)
    { this->LoadStatefile(args.empty() ? statefileFilenameOrDefault() : args[0]); },
    f3d::interactor::command_documentation_t{ "load_statefile [filename]",
      "restore the state from provided file, --statefile-filename or a default filename, `-` for "
      "the standard input" },
    complFilesystem);

  interactor.addCommand(
    "load_statefile_dialog", [this](const std::vector<std::string>&) { this->LoadStatefile(""); },
    f3d::interactor::command_documentation_t{ "load_statefile_dialog",
      "restore the state from a file picked with a file dialog (requires the tinyfiledialogs "
      "module)" });

#if F3D_MODULE_CLIP
  interactor.removeCommand("save_statefile_to_clipboard");
  interactor.addCommand(
    "save_statefile_to_clipboard",
    [this](const std::vector<std::string>&) { this->SaveStatefileToClipboard(); },
    f3d::interactor::command_documentation_t{
      "save_statefile_to_clipboard", "save the current state into the system clipboard" });

  interactor.removeCommand("load_statefile_from_clipboard");
  interactor.addCommand(
    "load_statefile_from_clipboard",
    [this](const std::vector<std::string>&) { this->LoadStatefileFromClipboard(); },
    f3d::interactor::command_documentation_t{
      "load_statefile_from_clipboard", "restore the state from the system clipboard" });
#endif

  // This replace an existing command in libf3d
  interactor.removeCommand("add_files");
  interactor.addCommand(
    "add_files",
    [this](const std::vector<std::string>& files)
    {
      int index = -1;
      for (const std::string& file : files)
      {
        index = this->AddFile(f3d::utils::collapsePath(file));
      }
      if (index > -1)
      {
        this->LoadFileGroup(index);
      }
    },
    f3d::interactor::command_documentation_t{
      "add_files path/to/file [path/to/another_file]", "add files to the scene" },
    complFilesystem);

  interactor.addCommand(
    "set_hdri",
    [this](const std::vector<std::string>& files)
    {
      if (!files.empty())
      {
        // Set the first file has an HDRI
        f3d::options& options = this->Internals->Engine->getOptions();
        options.render.hdri.file = f3d::utils::collapsePath(files[0]);
        options.render.hdri.ambient = true;
        options.render.background.skybox = "enabled";

        // Rendering now is needed for correct lighting
        this->Render();
      }
    },
    f3d::interactor::command_documentation_t{
      "set_hdri [path/to/hdri]", "set and use an HDRI image" },
    complFilesystem);

  interactor.addCommand(
    "add_files_or_set_hdri",
    [this](const std::vector<std::string>& files)
    {
      int index = -1;
      for (const std::string& file : files)
      {
        if (F3DInternals::HasHDRIExtension(file))
        {
          // TODO: add a image::canRead

          // Load the file as an HDRI instead of adding it.
          f3d::options& options = this->Internals->Engine->getOptions();
          options.render.hdri.file = f3d::utils::collapsePath(file);
          options.render.hdri.ambient = true;
          options.render.background.skybox = "enabled";

          // Rendering now is needed for correct lighting
          this->Render();
        }
        else
        {
          index = this->AddFile(f3d::utils::collapsePath(file));
        }
      }
      if (index > -1)
      {
        this->LoadFileGroup(index);
      }
    },
    f3d::interactor::command_documentation_t{
      "add_files_or_set_hdri [path/to/file1] [path/to/file2]",
      "add_files or set_hdri depending on the file extension" },
    complFilesystem);

#if F3D_MODULE_TINYFILEDIALOGS
  interactor.addCommand(
    "open_file_dialog",
    [this](const std::vector<std::string>&)
    {
      const std::vector<std::string> filters = F3DStarter::GetExtensions();
      std::vector<const char*> cstrings;
      cstrings.reserve(filters.size());
      for (const auto& filter : filters)
      {
        cstrings.push_back(filter.c_str());
      }

      std::optional<std::string> file = f3d::utils::getEnv("CTEST_OPEN_DIALOG_FILE");
      if (!file.has_value())
      {
#ifdef __APPLE__
        F3DNSDelegate::ShowOpenFileDialog(cstrings.data(), cstrings.size());
#else
        const char* ptr = tinyfd_openFileDialog("Open File", nullptr,
          static_cast<int>(cstrings.size()), cstrings.data(), "Supported Files", false);
        if (ptr)
        {
          file = ptr;
        }
#endif
      }

      if (file.has_value())
      {
        const int index = this->AddFile(file.value());
        if (index > -1)
        {
          this->LoadFileGroup(index);
        }
      }
    },
    f3d::interactor::command_documentation_t{
      "open_file_dialog", "open a file dialog to select a file to load" });
#endif
  interactor.addCommand(
    "exit", [&](const std::vector<std::string>&) { interactor.stop(); },
    f3d::interactor::command_documentation_t{ "exit", "quit the application" });
}
