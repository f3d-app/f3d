#include <pybind11/functional.h>
#include <pybind11/operators.h>
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <pybind11/stl/filesystem.h>

#include <utility>

#include "camera.h"
#include "engine.h"
#include "image.h"
#include "interactor.h"
#include "log.h"
#include "mesh_view.h"
#include "options.h"
#include "scene.h"
#include "types.h"
#include "utils.h"
#include "video_encoder.h"
#include "window.h"

namespace py = pybind11;

template<typename T, size_t S>
bool load_array(const py::handle& src, bool convert, std::array<T, S>& value)
{
  if (!py::isinstance<py::sequence>(src))
  {
    return false;
  }
  const py::sequence l = py::reinterpret_borrow<py::sequence>(src);
  if (l.size() != S)
  {
    return false;
  }

  size_t i = 0;
  for (auto it : l)
  {
    value[i++] = py::cast<T>(it);
  }
  return true;
}

template<>
class py::detail::type_caster<f3d::point3_t>
{
public:
  bool load(handle src, bool convert)
  {
    return load_array(src, convert, value);
  }

  static handle cast(const f3d::point3_t& src, return_value_policy, handle /* parent */)
  {
    return Py_BuildValue("ddd", src[0], src[1], src[2]);
  }

  PYBIND11_TYPE_CASTER(f3d::point3_t, const_name("f3d.point3_t"));
};

template<>
class py::detail::type_caster<f3d::vector3_t>
{
public:
  bool load(handle src, bool convert)
  {
    return load_array(src, convert, value);
  }

  static handle cast(const f3d::vector3_t& src, return_value_policy, handle /* parent */)
  {
    return Py_BuildValue("ddd", src[0], src[1], src[2]);
  }

  PYBIND11_TYPE_CASTER(f3d::vector3_t, const_name("f3d.vector3_t"));
};

std::pair<size_t, f3d::mesh_view::data_array_t> fromBuffer(const py::buffer& buf)
{
  py::buffer_info info = buf.request();

  f3d::mesh_view::data_array_t dataArray;

  if (info.item_type_is_equivalent_to<uint8_t>())
  {
    dataArray.type = f3d::mesh_view::data_type::U8;
    dataArray.stride = info.strides[0] / sizeof(uint8_t);
  }
  else if (info.item_type_is_equivalent_to<int8_t>())
  {
    dataArray.type = f3d::mesh_view::data_type::I8;
    dataArray.stride = info.strides[0] / sizeof(int8_t);
  }
  else if (info.item_type_is_equivalent_to<uint16_t>())
  {
    dataArray.type = f3d::mesh_view::data_type::U16;
    dataArray.stride = info.strides[0] / sizeof(uint16_t);
  }
  else if (info.item_type_is_equivalent_to<int16_t>())
  {
    dataArray.type = f3d::mesh_view::data_type::I16;
    dataArray.stride = info.strides[0] / sizeof(int16_t);
  }
  else if (info.item_type_is_equivalent_to<uint32_t>())
  {
    dataArray.type = f3d::mesh_view::data_type::U32;
    dataArray.stride = info.strides[0] / sizeof(uint32_t);
  }
  else if (info.item_type_is_equivalent_to<int32_t>())
  {
    dataArray.type = f3d::mesh_view::data_type::I32;
    dataArray.stride = info.strides[0] / sizeof(int32_t);
  }
  else if (info.item_type_is_equivalent_to<float>())
  {
    dataArray.type = f3d::mesh_view::data_type::F32;
    dataArray.stride = info.strides[0] / sizeof(float);
  }
  else if (info.item_type_is_equivalent_to<double>())
  {
    dataArray.type = f3d::mesh_view::data_type::F64;
    dataArray.stride = info.strides[0] / sizeof(double);
  }
  else
  {
    throw std::runtime_error("Unsupported scalar type!");
  }

  if (info.ndim == 1)
  {
    dataArray.components = 1;
  }
  else if (info.ndim == 2)
  {
    dataArray.components = info.shape[1];
  }
  else
  {
    throw std::runtime_error("Incompatible buffer dimension!");
  }

  dataArray.data = info.ptr;

  return { info.shape[0], std::move(dataArray) };
}

PYBIND11_MODULE(pyf3d, module)
{
  module.doc() = "f3d library bindings";

  // f3d::image
  py::class_<f3d::image> image(module, "Image");

  py::enum_<f3d::image::SaveFormat>(image, "SaveFormat")
    .value("PNG", f3d::image::SaveFormat::PNG)
    .value("JPG", f3d::image::SaveFormat::JPG)
    .value("TIF", f3d::image::SaveFormat::TIF)
    .value("BMP", f3d::image::SaveFormat::BMP)
    .export_values();

  py::enum_<f3d::image::ChannelType>(image, "ChannelType")
    .value("BYTE", f3d::image::ChannelType::BYTE)
    .value("SHORT", f3d::image::ChannelType::SHORT)
    .value("FLOAT", f3d::image::ChannelType::FLOAT)
    .export_values();

  auto setImageBytes = [](f3d::image& img, const py::bytes& data)
  {
    const py::buffer_info info(py::buffer(data).request());
    const size_t expectedSize =
      img.getChannelCount() * img.getWidth() * img.getHeight() * img.getChannelTypeSize();
    if (info.itemsize != 1 || info.size != expectedSize)
    {
      throw py::value_error();
    }
    img.setContent(info.ptr);
  };

  auto getImageBytes = [](const f3d::image& img)
  {
    const size_t expectedSize =
      img.getChannelCount() * img.getWidth() * img.getHeight() * img.getChannelTypeSize();
    return py::bytes(static_cast<char*>(img.getContent()), expectedSize);
  };

  auto getFileBytes = [](const f3d::image& img, f3d::image::SaveFormat format)
  {
    std::vector<unsigned char> result = img.saveBuffer(format);
    return py::bytes(reinterpret_cast<char*>(result.data()), result.size());
  };

  image //
    .def(py::init<>())
    .def(py::init<const std::filesystem::path&>())
    .def(py::init<unsigned int, unsigned int, unsigned int, f3d::image::ChannelType>())
    .def(py::init(
      [](const py::bytes& buffer)
      {
        const py::buffer_info info(py::buffer(buffer).request());
        return f3d::image(reinterpret_cast<std::byte*>(info.ptr), info.size);
      }))
    .def(py::self == py::self)
    .def(py::self != py::self)
    .def_static("supported_formats", &f3d::image::getSupportedFormats)
    .def_property_readonly("width", &f3d::image::getWidth)
    .def_property_readonly("height", &f3d::image::getHeight)
    .def_property_readonly("channel_count", &f3d::image::getChannelCount)
    .def_property_readonly("channel_type", &f3d::image::getChannelType)
    .def_property_readonly("channel_type_size", &f3d::image::getChannelTypeSize)
    .def_property("content", getImageBytes, setImageBytes)
    .def("compare", &f3d::image::compare)
    .def(
      "save", &f3d::image::save, py::arg("path"), py::arg("format") = f3d::image::SaveFormat::PNG)
    .def("save_buffer", getFileBytes, py::arg("format") = f3d::image::SaveFormat::PNG)
    .def("_repr_png_",
      [&](const f3d::image& img) { return getFileBytes(img, f3d::image::SaveFormat::PNG); })
    .def("to_terminal_text", [](const f3d::image& img) { return img.toTerminalText(); })
    .def("to_clipboard", &f3d::image::toClipboard,
      "Copy this image to the system clipboard. Only 8-bit RGB and RGBA images are supported.")
    .def_static("from_clipboard", &f3d::image::fromClipboard,
      "Read an image from the system clipboard. Only 8-bit RGB and RGBA images are supported.")
    .def("set_metadata", &f3d::image::setMetadata)
    .def("get_metadata",
      [](const f3d::image& img, const std::string& key)
      {
        try
        {
          return img.getMetadata(key);
        }
        catch (const f3d::image::metadata_exception&)
        {
          throw py::key_error(key);
        }
      })
    .def("all_metadata", &f3d::image::allMetadata)
    .def("normalized_pixel", &f3d::image::getNormalizedPixel);

  // f3d::video_frame
  py::class_<f3d::video_frame, std::shared_ptr<f3d::video_frame>> video_frame(module, "VideoFrame");
  video_frame.def("set_timestamp", &f3d::video_frame::setTimestamp, py::arg("timestamp"));

  // f3d::video_packet
  py::class_<f3d::video_packet, std::shared_ptr<f3d::video_packet>> video_packet(
    module, "VideoPacket");
  video_packet
    .def("get_packet_data",
      [](const f3d::video_packet& packet) -> py::bytes
      {
        const auto* data = packet.getPacketData();
        if (!data || packet.getPacketSize() == 0)
        {
          return {};
        }
        return py::bytes(reinterpret_cast<const char*>(data), packet.getPacketSize());
      })
    .def("get_timestamp", &f3d::video_packet::getTimestamp)
    .def("is_key_frame", &f3d::video_packet::isKeyFrame);

  // f3d::video_encoder
  py::enum_<f3d::video_encoder::codec>(module, "VideoEncoderCodec")
    .value("H264", f3d::video_encoder::codec::H264)
    .value("HEVC", f3d::video_encoder::codec::HEVC)
    .value("VP8", f3d::video_encoder::codec::VP8)
    .value("VP9", f3d::video_encoder::codec::VP9)
    .value("AV1", f3d::video_encoder::codec::AV1)
    .value("EXPLICIT", f3d::video_encoder::codec::EXPLICIT)
    .export_values();

  py::class_<f3d::video_encoder::params> video_encoder_params(module, "VideoEncoderParams");
  video_encoder_params.def(py::init<>())
    .def_readwrite("codec", &f3d::video_encoder::params::Codec)
    .def_readwrite("explicit_codec_name", &f3d::video_encoder::params::ExplicitCodecName)
    .def_readwrite("width", &f3d::video_encoder::params::Width)
    .def_readwrite("height", &f3d::video_encoder::params::Height)
    .def_readwrite("frame_rate", &f3d::video_encoder::params::FrameRate)
    .def_readwrite("bitrate", &f3d::video_encoder::params::Bitrate)
    .def_readwrite("low_latency", &f3d::video_encoder::params::LowLatency);

  py::class_<f3d::video_encoder, std::shared_ptr<f3d::video_encoder>> video_encoder(
    module, "VideoEncoder");
  video_encoder.def_static("create", &f3d::video_encoder::create, py::arg("params"))
    .def_static("get_available_encoders", &f3d::video_encoder::getAvailableEncoders)
    .def_property_readonly("width", &f3d::video_encoder::getWidth)
    .def_property_readonly("height", &f3d::video_encoder::getHeight)
    .def("listen", &f3d::video_encoder::listen, py::arg("callback"))
    .def("submit", &f3d::video_encoder::submit, py::arg("frame"))
    .def("flush", &f3d::video_encoder::flush, py::call_guard<py::gil_scoped_release>());

  // f3d::options
  py::class_<f3d::options> options(module, "Options");

  py::enum_<f3d::options::domain_style>(options, "DomainStyle")
    .value("RANGE", f3d::options::domain_style::RANGE)
    .value("ENUM", f3d::options::domain_style::ENUM)
    .value("INDEX", f3d::options::domain_style::INDEX)
    .export_values();

  py::enum_<f3d::options::option_type>(options, "OptionType")
    .value("BOOL", f3d::options::option_type::BOOL)
    .value("INT", f3d::options::option_type::INT)
    .value("DOUBLE", f3d::options::option_type::DOUBLE)
    .value("RATIO", f3d::options::option_type::RATIO)
    .value("STRING", f3d::options::option_type::STRING)
    .value("PATH", f3d::options::option_type::PATH)
    .value("COLOR", f3d::options::option_type::COLOR)
    .value("DIRECTION", f3d::options::option_type::DIRECTION)
    .value("COLORMAP", f3d::options::option_type::COLORMAP)
    .value("TRANSFORM2D", f3d::options::option_type::TRANSFORM2D)
    .value("DOUBLE_VECTOR", f3d::options::option_type::DOUBLE_VECTOR)
    .value("INT_VECTOR", f3d::options::option_type::INT_VECTOR)
    .export_values();

  options //
    .def(py::init<>())
    .def("__setitem__",
      [](f3d::options& opts, const std::string& key, const f3d::option_variant_t& value)
      {
        try
        {
          opts.set(key, value);
        }
        catch (const f3d::options::inexistent_exception&)
        {
          throw py::key_error(key);
        }
        catch (const f3d::options::incompatible_exception&)
        {
          // failed to set an `int`, try again as `double`
          if (std::holds_alternative<int>(value))
          {
            opts.set(key, static_cast<double>(std::get<int>(value)));
          }
          // failed to set a `vector<int>`, try again as `vector<double>`
          else if (std::holds_alternative<std::vector<int>>(value))
          {
            const std::vector<int>& ints = std::get<std::vector<int>>(value);
            const std::vector<double> doubles(ints.begin(), ints.end());
            opts.set(key, doubles);
          }
          // failed to set a `string`, parse and try again
          else if (std::holds_alternative<std::string>(value))
          {
            try
            {
              opts.setAsString(key, std::get<std::string>(value));
            }
            catch (const f3d::options::parsing_exception&)
            {
              throw py::value_error(std::get<std::string>(value));
            }
          }
          else
          {
            throw py::type_error(key);
          }
        }
      })
    .def("__getitem__",
      [](f3d::options& opts, const std::string& key)
      {
        try
        {
          return opts.get(key);
        }
        catch (const f3d::options::inexistent_exception&)
        {
          throw py::key_error(key);
        }
      })
    .def("__len__", [](f3d::options& opts) { return opts.getNames().size(); })
    .def(
      "__iter__",
      [](f3d::options& opts)
      {
        const auto names = py::cast(opts.getNames()); // won't work without cast
        return make_iterator(names);
      },
      py::keep_alive<0, 1>())
    .def("keys", &f3d::options::getNames) // to do `dict(options)`
    .def("toggle", &f3d::options::toggle)
    .def("is_same", &f3d::options::isSame)
    .def("has_value", &f3d::options::hasValue)
    .def("copy", &f3d::options::copy)
    .def_static("get_all_names", &f3d::options::getAllNames)
    .def("get_closest_option", &f3d::options::getClosestOption)
    .def("is_optional", &f3d::options::isOptional)
    .def("reset", &f3d::options::reset)
    .def("remove_value", &f3d::options::removeValue)
    .def("has_domain", &f3d::options::hasDomain)
    .def("get_domain_style", &f3d::options::getDomainStyle)
    .def("get_range_domain",
      [](const f3d::options& opts, std::string_view name)
        -> std::variant<std::tuple<int, int, int>, std::tuple<double, double, double>>
      {
        f3d::options::DomainRange<f3d::option_variant_t> domain = opts.getRangeDomain(name);
        // min, max and increment all hold the same alternative (int or double)
        if (std::holds_alternative<int>(domain.min))
        {
          return std::make_tuple(
            std::get<int>(domain.min), std::get<int>(domain.max), std::get<int>(domain.increment));
        }
        if (std::holds_alternative<double>(domain.min))
        {
          return std::make_tuple(std::get<double>(domain.min), std::get<double>(domain.max),
            std::get<double>(domain.increment));
        }
        assert(false); // opts.getRangeDomain(name) would have thrown on anything not int or double
        return {};
      })
    .def("get_enum_domain",
      [](const f3d::options& opts, std::string_view name)
      {
        f3d::options::DomainEnum<f3d::option_variant_t> domain = opts.getEnumDomain(name);

        // only string is supported for now
        std::list<std::string> list;
        list.resize(domain.enumeration.size());
        std::ranges::transform(domain.enumeration, list.begin(),
          [](const auto& value) { return std::get<std::string>(value); });
        return list;
      })
    .def("get_index_domain",
      [](const f3d::options& opts, std::string_view name)
      {
        const f3d::options::DomainIndex domain = opts.getIndexDomain(name);
        return domain.max;
      })
    .def("increase", &f3d::options::increase)
    .def("decrease", &f3d::options::decrease)
    .def("cycle", &f3d::options::cycle)
    .def("get_type", &f3d::options::getType);

  // f3d::utils
  py::class_<f3d::utils> utils(module, "Utils");

  py::enum_<f3d::utils::KnownFolder>(utils, "KnownFolder")
    .value("ROAMINGAPPDATA", f3d::utils::KnownFolder::ROAMINGAPPDATA)
    .value("LOCALAPPDATA", f3d::utils::KnownFolder::LOCALAPPDATA)
    .value("PICTURES", f3d::utils::KnownFolder::PICTURES)
    .export_values();

  utils //
    .def_static("text_distance", &f3d::utils::textDistance)
    .def_static("collapse_path", &f3d::utils::collapsePath)
    .def_static("tokenize", &f3d::utils::tokenize, py::arg("str"), py::arg("keep_comments") = true)
    .def_static(
      "glob_to_regex", &f3d::utils::globToRegex, py::arg("glob"), py::arg("path_separator") = '/')
    .def_static("get_env", &f3d::utils::getEnv)
    .def_static("get_known_folder", &f3d::utils::getKnownFolder);

  // f3d::interactor
  py::class_<f3d::interaction_bind_t> interaction_bind(module, "InteractionBind");

  py::enum_<f3d::interaction_bind_t::ModifierKeys>(interaction_bind, "ModifierKeys")
    .value("ANY", f3d::interaction_bind_t::ModifierKeys::ANY)
    .value("NONE", f3d::interaction_bind_t::ModifierKeys::NONE)
    .value("CTRL", f3d::interaction_bind_t::ModifierKeys::CTRL)
    .value("SHIFT", f3d::interaction_bind_t::ModifierKeys::SHIFT)
    .value("CTRL_SHIFT", f3d::interaction_bind_t::ModifierKeys::CTRL_SHIFT)
    .export_values();
  interaction_bind.def(py::init<const f3d::interaction_bind_t::ModifierKeys&, const std::string&>())
    .def_readwrite("mod", &f3d::interaction_bind_t::mod)
    .def_readwrite("inter", &f3d::interaction_bind_t::inter)
    .def("format", &f3d::interaction_bind_t::format);

  py::class_<f3d::interactor_state_t> interactor_state(module, "InteractorState");

  interactor_state.def(py::init<>())
    .def_readonly("animation_time", &f3d::interactor_state_t::animationTime);

  py::class_<f3d::interactor, std::unique_ptr<f3d::interactor, py::nodelete>> interactor(
    module, "Interactor");

  py::enum_<f3d::interactor::BindingType>(interactor, "BindingType")
    .value("CYCLIC", f3d::interactor::BindingType::CYCLIC)
    .value("NUMERICAL", f3d::interactor::BindingType::NUMERICAL)
    .value("TOGGLE", f3d::interactor::BindingType::TOGGLE)
    .value("OTHER", f3d::interactor::BindingType::OTHER)
    .export_values();
  py::enum_<f3d::interactor::MouseButton>(interactor, "MouseButton")
    .value("LEFT", f3d::interactor::MouseButton::LEFT)
    .value("MIDDLE", f3d::interactor::MouseButton::MIDDLE)
    .value("RIGHT", f3d::interactor::MouseButton::RIGHT)
    .export_values();

  py::enum_<f3d::interactor::WheelDirection>(interactor, "WheelDirection")
    .value("FORWARD", f3d::interactor::WheelDirection::FORWARD)
    .value("BACKWARD", f3d::interactor::WheelDirection::BACKWARD)
    .value("LEFT", f3d::interactor::WheelDirection::LEFT)
    .value("RIGHT", f3d::interactor::WheelDirection::RIGHT)
    .export_values();

  py::enum_<f3d::interactor::InputAction>(interactor, "InputAction")
    .value("PRESS", f3d::interactor::InputAction::PRESS)
    .value("RELEASE", f3d::interactor::InputAction::RELEASE)
    .export_values();

  py::enum_<f3d::interactor::InputModifier>(interactor, "InputModifier")
    .value("NONE", f3d::interactor::InputModifier::NONE)
    .value("CTRL", f3d::interactor::InputModifier::CTRL)
    .value("SHIFT", f3d::interactor::InputModifier::SHIFT)
    .value("CTRL_SHIFT", f3d::interactor::InputModifier::CTRL_SHIFT)
    .export_values();

  interactor //
    .def("enable_camera_movement", &f3d::interactor::enableCameraMovement,
      "Enable the camera interaction")
    .def("disable_camera_movement", &f3d::interactor::disableCameraMovement,
      "Disable the camera interaction")
    .def("set_event_loop_user_callback", &f3d::interactor::setEventLoopUserCallback,
      "Set the user callback of the event loop", py::arg("user_callback") = nullptr)
    .def(
      "set_notification_callback",
      [](f3d::interactor& interactor, const py::object& callback)
      {
        if (callback.is_none())
        {
          interactor.setNotificationCallback(nullptr);
          return;
        }

        auto cb = [=](const std::string& desc, const std::string& value, const std::string& bind,
                    double duration) -> bool
        { return py::bool_(callback(desc, value, bind, duration)); };

        interactor.setNotificationCallback(cb);
      },
      "Set the notification callback (desc, value, bind, duration) -> bool", py::arg("callback"))
    .def("trigger_mod_update", &f3d::interactor::triggerModUpdate, "Trigger a key modifier update")
    .def("trigger_mouse_button", &f3d::interactor::triggerMouseButton, "Trigger a mouse button")
    .def(
      "trigger_mouse_position", &f3d::interactor::triggerMousePosition, "Trigger a mouse position")
    .def("trigger_mouse_wheel", &f3d::interactor::triggerMouseWheel, "Trigger a mouse wheel")
    .def("trigger_keyboard_key", &f3d::interactor::triggerKeyboardKey, "Trigger a keyboard input")
    .def("trigger_text_character", &f3d::interactor::triggerTextCharacter,
      "Trigger a text character input")
    .def(
      "trigger_event_loop", &f3d::interactor::triggerEventLoop, "Manually trigger the event loop.")
    .def("play_interaction", &f3d::interactor::playInteraction, "Play an interaction file")
    .def("record_interaction", &f3d::interactor::recordInteraction, "Record an interaction file")
    .def("start", &f3d::interactor::start, "Start the interactor and the event loop",
      py::arg("delta_time") = 1.0 / 30)
    .def("stop", &f3d::interactor::stop, "Stop the interactor and the event loop")
    .def(
      "request_render", &f3d::interactor::requestRender, "Request a render on the next event loop")
    .def("request_stop", &f3d::interactor::requestStop, "Stop on the next event loop")
    .def("init_commands", &f3d::interactor::initCommands,
      "Remove all commands and add all default command callbacks")
    .def("add_command", &f3d::interactor::addCommand, "Add a command", py::arg("action"),
      py::arg("callback"), py::arg("doc") = std::nullopt, py::arg("completion_callback") = nullptr)
    .def("remove_command", &f3d::interactor::removeCommand, "Remove a command")
    .def("get_command_actions", &f3d::interactor::getCommandActions, "Get all command actions")
    .def("trigger_command", &f3d::interactor::triggerCommand, "Trigger a command",
      py::arg("command"), py::arg("keep_comments") = true)
    .def("init_bindings", &f3d::interactor::initBindings,
      "Remove all bindings and add default bindings")
    .def("remove_binding", &f3d::interactor::removeBinding, "Remove interaction commands")
    .def("get_bind_groups", &f3d::interactor::getBindGroups)
    .def("get_binds_for_group", &f3d::interactor::getBindsForGroup)
    .def("get_binds", &f3d::interactor::getBinds)
    .def("get_binding_documentation", &f3d::interactor::getBindingDocumentation)
    .def("get_binding_type", &f3d::interactor::getBindingType)
    .def("trigger_notification", &f3d::interactor::triggerNotification,
      "Trigger a single text line notification at the bottom left of viewport", py::arg("desc"),
      py::arg("value") = "", py::arg("duration") = 3.0);

  interactor.def(
    "add_binding",
    [](f3d::interactor& interactor, const f3d::interaction_bind_t& bind,
      std::vector<std::string> commands, std::string group,
      std::function<std::pair<std::string, std::string>()> docCb, f3d::interactor::BindingType type,
      bool notify, bool repeat)
    {
      interactor.addBinding({
        .Bind = bind,
        .Commands = commands,
        .Group = group,
        .DocCallback = docCb,
        .Type = type,
        .Notify = notify,
        .Repeat = repeat,
      });
    },
    "Add binding commands", py::kw_only(), py::arg("bind"), py::arg("command"), py::arg("group"),
    py::arg("documentation_callback") = nullptr,
    py::arg("type") = f3d::interactor::BindingType::OTHER, py::arg("notify") = true,
    py::arg("repeat") = false);

  // f3d::mesh_t
  py::class_<f3d::mesh_t>(module, "Mesh")
    .def(py::init<>())
    .def(py::init<const std::vector<float>&, const std::vector<float>&, const std::vector<float>&,
           const std::vector<unsigned int>&, const std::vector<unsigned int>&>(),
      py::arg("points"), py::arg("normals") = std::vector<float>(),
      py::arg("texture_coordinates") = std::vector<float>(),
      py::arg("face_sides") = std::vector<unsigned int>(),
      py::arg("face_indices") = std::vector<unsigned int>())
    .def_readwrite("points", &f3d::mesh_t::points)
    .def_readwrite("normals", &f3d::mesh_t::normals)
    .def_readwrite("texture_coordinates", &f3d::mesh_t::texture_coordinates)
    .def_readwrite("face_sides", &f3d::mesh_t::face_sides)
    .def_readwrite("face_indices", &f3d::mesh_t::face_indices);

  // f3d::mesh_view
  py::class_<f3d::mesh_view::memory_view_t>(module, "MeshMemoryView", py::buffer_protocol())
    .def(py::init<>())
    .def_property("points", nullptr,
      [](f3d::mesh_view::memory_view_t& self, py::buffer b)
      {
        auto [count, dataArray] = fromBuffer(std::move(b));

        self.pointCount = count;
        const bool timeDependent = self.points.timeDependent;
        self.points = std::move(dataArray);
        self.points.timeDependent = timeDependent;
      })
    .def_property("points_time_dependent", nullptr,
      [](f3d::mesh_view::memory_view_t& self, bool timeDependent)
      { self.points.timeDependent = timeDependent; })
    .def_property("normals", nullptr,
      [](f3d::mesh_view::memory_view_t& self, py::buffer b)
      {
        auto [count, dataArray] = fromBuffer(std::move(b));

        if (count != self.pointCount)
        {
          throw std::runtime_error("Incompatible buffer shape: point count does not match!");
        }

        const bool timeDependent = self.normals.timeDependent;
        self.normals = std::move(dataArray);
        self.normals.timeDependent = timeDependent;
      })
    .def_property("normals_time_dependent", nullptr,
      [](f3d::mesh_view::memory_view_t& self, bool timeDependent)
      { self.normals.timeDependent = timeDependent; })
    .def_property("texture_coordinates", nullptr,
      [](f3d::mesh_view::memory_view_t& self, py::buffer b)
      {
        auto [count, dataArray] = fromBuffer(std::move(b));

        if (count != self.pointCount)
        {
          throw std::runtime_error("Incompatible buffer shape: point count does not match!");
        }

        const bool timeDependent = self.textureCoordinates.timeDependent;
        self.textureCoordinates = std::move(dataArray);
        self.textureCoordinates.timeDependent = timeDependent;
      })
    .def_property("texture_coordinates_time_dependent", nullptr,
      [](f3d::mesh_view::memory_view_t& self, bool timeDependent)
      { self.textureCoordinates.timeDependent = timeDependent; })
    .def_property("vertices_offsets", nullptr,
      [](f3d::mesh_view::memory_view_t& self, py::buffer b)
      {
        auto [count, array] = fromBuffer(std::move(b));
        self.vertices.offsetCount = count;
        const bool timeDependent = self.vertices.offsets.timeDependent;
        self.vertices.offsets = std::move(array);
        self.vertices.offsets.timeDependent = timeDependent;
      })
    .def_property("vertices_indices", nullptr,
      [](f3d::mesh_view::memory_view_t& self, py::buffer b)
      {
        auto [count, array] = fromBuffer(std::move(b));
        self.vertices.indexCount = count;
        const bool timeDependent = self.vertices.indices.timeDependent;
        self.vertices.indices = std::move(array);
        self.vertices.indices.timeDependent = timeDependent;
      })
    .def_property("vertices_time_dependent", nullptr,
      [](f3d::mesh_view::memory_view_t& self, bool timeDependent)
      {
        self.vertices.indices.timeDependent = timeDependent;
        self.vertices.offsets.timeDependent = timeDependent;
      })
    .def_property("lines_offsets", nullptr,
      [](f3d::mesh_view::memory_view_t& self, py::buffer b)
      {
        auto [count, array] = fromBuffer(std::move(b));
        self.lines.offsetCount = count;
        const bool timeDependent = self.lines.offsets.timeDependent;
        self.lines.offsets = std::move(array);
        self.lines.offsets.timeDependent = timeDependent;
      })
    .def_property("lines_indices", nullptr,
      [](f3d::mesh_view::memory_view_t& self, py::buffer b)
      {
        auto [count, array] = fromBuffer(std::move(b));
        self.lines.indexCount = count;
        const bool timeDependent = self.lines.indices.timeDependent;
        self.lines.indices = std::move(array);
        self.lines.indices.timeDependent = timeDependent;
      })
    .def_property("lines_time_dependent", nullptr,
      [](f3d::mesh_view::memory_view_t& self, bool timeDependent)
      {
        self.lines.indices.timeDependent = timeDependent;
        self.lines.offsets.timeDependent = timeDependent;
      })
    .def_property("polygons_offsets", nullptr,
      [](f3d::mesh_view::memory_view_t& self, py::buffer b)
      {
        auto [count, array] = fromBuffer(std::move(b));
        self.polygons.offsetCount = count;
        const bool timeDependent = self.polygons.offsets.timeDependent;
        self.polygons.offsets = std::move(array);
        self.polygons.offsets.timeDependent = timeDependent;
      })
    .def_property("polygons_indices", nullptr,
      [](f3d::mesh_view::memory_view_t& self, py::buffer b)
      {
        auto [count, array] = fromBuffer(std::move(b));
        self.polygons.indexCount = count;
        const bool timeDependent = self.polygons.indices.timeDependent;
        self.polygons.indices = std::move(array);
        self.polygons.indices.timeDependent = timeDependent;
      })
    .def_property("polygons_time_dependent", nullptr,
      [](f3d::mesh_view::memory_view_t& self, bool timeDependent)
      {
        self.polygons.indices.timeDependent = timeDependent;
        self.polygons.offsets.timeDependent = timeDependent;
      })
    .def_property("point_scalars", nullptr,
      [](f3d::mesh_view::memory_view_t& self, const py::dict& d)
      {
        self.pointScalars.clear();

        for (auto item : d)
        {
          f3d::mesh_view::data_array_t dataArray =
            fromBuffer(py::cast<py::buffer>(item.second)).second;
          dataArray.name = py::cast<std::string>(item.first);
          self.pointScalars.emplace_back(std::move(dataArray));
        }
      })
    .def("set_point_scalars_time_dependent",
      [](f3d::mesh_view::memory_view_t& self, const std::string& name, bool timeDependent)
      {
        auto it = std::ranges::find_if(self.pointScalars,
          [&name](const f3d::mesh_view::data_array_t& array) { return array.name == name; });
        if (it == self.pointScalars.end())
        {
          throw std::runtime_error("No point scalar with name " + name);
        }
        it->timeDependent = timeDependent;
      })
    .def_property("cell_scalars", nullptr,
      [](f3d::mesh_view::memory_view_t& self, const py::dict& d)
      {
        self.cellScalars.clear();

        for (auto item : d)
        {
          f3d::mesh_view::data_array_t dataArray =
            fromBuffer(py::cast<py::buffer>(item.second)).second;
          dataArray.name = py::cast<std::string>(item.first);
          self.cellScalars.emplace_back(std::move(dataArray));
        }
      })
    .def("set_cell_scalars_time_dependent",
      [](f3d::mesh_view::memory_view_t& self, const std::string& name, bool timeDependent)
      {
        auto it = std::ranges::find_if(self.cellScalars,
          [&name](const f3d::mesh_view::data_array_t& array) { return array.name == name; });
        if (it == self.cellScalars.end())
        {
          throw std::runtime_error("No cell scalar with name " + name);
        }
        it->timeDependent = timeDependent;
      });

  class PyMesh
    : public f3d::mesh_view
    , public py::trampoline_self_life_support
  {
  public:
    std::pair<double, double> getTimeRange() const override
    {
      const py::gil_scoped_acquire gil;
      const py::function fn = py::get_override(this, "get_time_range");
      if (fn)
      {
        return fn().cast<std::pair<double, double>>();
      }
      return f3d::mesh_view::getTimeRange();
    }

    std::string getName() const override
    {
      const py::gil_scoped_acquire gil;
      const py::function fn = py::get_override(this, "get_name");
      if (fn)
      {
        return fn().cast<std::string>();
      }
      return f3d::mesh_view::getName();
    }

    memory_view_t getMemoryView(double time) const override
    {
      const py::gil_scoped_acquire gil;
      const py::function fn = py::get_override(this, "get_memory_view");
      if (fn)
      {
        return fn(time).cast<memory_view_t>();
      }
      throw std::domain_error("Tried to call pure virtual function getMemoryView");
    }

    bool buffersNeedUpdate() const override
    {
      const py::gil_scoped_acquire gil;
      const py::function fn = py::get_override(this, "buffers_need_update");
      if (fn)
      {
        return fn().cast<bool>();
      }
      return false;
    }

    void buffersUpdated() override
    {
      const py::gil_scoped_acquire gil;
      const py::function fn = py::get_override(this, "buffers_updated");
      if (fn)
      {
        fn();
      }
    }
  };

  py::class_<f3d::mesh_view, PyMesh, py::smart_holder>(module, "MeshView")
    .def(py::init<>())
    .def("get_time_range", &f3d::mesh_view::getTimeRange)
    .def("get_name", &f3d::mesh_view::getName)
    .def("get_memory_view", &f3d::mesh_view::getMemoryView,
      py::arg("time").noconvert() // keep `float` not `SupportsFloat` for subclassing
    );

  // f3d::color_t
  py::class_<f3d::color_t>(module, "Color")
    .def(py::init<>())
    .def(py::init<double, double, double>(), py::arg("r"), py::arg("g"), py::arg("b"))
    .def_property(
      "r", [](const f3d::color_t& color) { return color.r(); },
      [](f3d::color_t& color, double value) { color[0] = value; })
    .def_property(
      "g", [](const f3d::color_t& color) { return color.g(); },
      [](f3d::color_t& color, double value) { color[1] = value; })
    .def_property(
      "b", [](const f3d::color_t& color) { return color.b(); },
      [](f3d::color_t& color, double value) { color[2] = value; })
    .def(
      "to_tuple",
      [](const f3d::color_t& color) { return std::make_tuple(color.r(), color.g(), color.b()); },
      "Convert color to a tuple of (r, g, b)")
    .def(
      "from_tuple",
      [](f3d::color_t& color, const std::tuple<double, double, double>& tuple)
      {
        color[0] = std::get<0>(tuple);
        color[1] = std::get<1>(tuple);
        color[2] = std::get<2>(tuple);
      },
      "Set color from a tuple of (r, g, b)");

  py::enum_<f3d::light_type>(module, "LightType")
    .value("HEADLIGHT", f3d::light_type::HEADLIGHT)
    .value("CAMERA_LIGHT", f3d::light_type::CAMERA_LIGHT)
    .value("SCENE_LIGHT", f3d::light_type::SCENE_LIGHT)
    .export_values();

  // f3d::light_state_t
  py::class_<f3d::light_state_t>(module, "LightState")
    .def(py::init<>())
    .def(py::init<const f3d::light_type&, const f3d::point3_t&, const f3d::color_t&,
           const f3d::vector3_t&, const bool&, const double&, const bool&, const bool&>(),
      py::arg("type") = f3d::light_type::SCENE_LIGHT,
      py::arg("position") = f3d::point3_t({ 0.0, 0.0, 0.0 }),
      py::arg_v("color", f3d::color_t({ 1.0, 1.0, 1.0 }), "Color(1.0, 1.0, 1.0)"),
      py::arg("direction") = f3d::vector3_t({ 1.0, 0.0, 0.0 }), py::arg("positional_light") = false,
      py::arg("intensity") = 1.0, py::arg("switch_state") = true, py::arg("cast_shadows") = false)
    .def_readwrite("type", &f3d::light_state_t::type)
    .def_readwrite("color", &f3d::light_state_t::color)
    .def_readwrite("position", &f3d::light_state_t::position)
    .def_readwrite("direction", &f3d::light_state_t::direction)
    .def_readwrite("positional_light", &f3d::light_state_t::positionalLight)
    .def_readwrite("intensity", &f3d::light_state_t::intensity)
    .def_readwrite("switch_state", &f3d::light_state_t::switchState)
    .def_readwrite("cast_shadows", &f3d::light_state_t::castShadows);

  // f3d::file_availability
  py::enum_<f3d::file_availability>(module, "FileAvailability")
    .value("SUPPORTED", f3d::file_availability::SUPPORTED)
    .value("UNSUPPORTED_EXTENSION", f3d::file_availability::UNSUPPORTED_EXTENSION)
    .value("UNSUPPORTED_CONTENT", f3d::file_availability::UNSUPPORTED_CONTENT)
    .value("EMPTY_STREAM", f3d::file_availability::EMPTY_STREAM)
    .export_values();

  // f3d::node_state_t
  py::class_<f3d::node_state_t>(module, "NodeState")
    .def(py::init<>())
    .def_readonly("id", &f3d::node_state_t::id)
    .def_readonly("parent_id", &f3d::node_state_t::parentId)
    .def_readonly("level", &f3d::node_state_t::level)
    .def_readonly("label", &f3d::node_state_t::label)
    .def_readonly("visible", &f3d::node_state_t::visible)
    .def_readonly("has_children", &f3d::node_state_t::hasChildren)
    .def_readonly("collapsed", &f3d::node_state_t::collapsed);

  // f3d::scene_info_t
  py::class_<f3d::scene_info_t>(module, "SceneInfo")
    .def(py::init<>())
    .def_readonly("number_of_files", &f3d::scene_info_t::numberOfFiles)
    .def_readonly("number_of_actors", &f3d::scene_info_t::numberOfActors)
    .def_readonly("number_of_points", &f3d::scene_info_t::numberOfPoints)
    .def_readonly("number_of_cells", &f3d::scene_info_t::numberOfCells);

  // f3d::animation
  py::class_<f3d::animation, std::unique_ptr<f3d::animation, py::nodelete>> animation(
    module, "Animation");

  animation
    .def_property(
      "delta_time", [](f3d::animation& anim) { return anim.getDeltaTime(); },
      &f3d::animation::setDeltaTime)
    .def_property_readonly("current_time", &f3d::animation::getCurrentTime)
    .def("load_time", &f3d::animation::loadTime)
    .def("get_time_range", &f3d::animation::getTimeRange)
    .def("get_key_frames", &f3d::animation::getKeyFrames)
    .def("count", &f3d::animation::count)
    .def("get_name", &f3d::animation::getName, py::arg("index") = std::nullopt,
      "Returns the animation at an index (defaults to current)")
    .def("get_names", &f3d::animation::getNames, "Returns all animation names")
    .def("toggle", py::overload_cast<>(&f3d::animation::toggle), "Toggle the animation")
    .def("start", py::overload_cast<>(&f3d::animation::start), "Start the animation")
    .def("stop", &f3d::animation::stop, "Stop the animation")
    .def("reset", &f3d::animation::reset, "Reset the animation to initial state")
    .def("tick", &f3d::animation::tick,
      "Advance the animation by the current deltaTime if it is playing")
    .def("is_playing", &f3d::animation::isPlaying,
      "Returns True if the animation is currently playing");

  // DEPRECATED

  // f3d::animation::Direction
  py::enum_<f3d::animation::Direction>(animation, "Direction")
    .value("FORWARD", f3d::animation::Direction::FORWARD)
    .value("BACKWARD", f3d::animation::Direction::BACKWARD)
    .export_values();

// Hide deprecation warnings
// We cannot use macros.h here
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#elif defined(_MSC_VER)
#pragma(warning(push))
#pragma(warning(disable : 4996))
#endif

  animation
    .def("toggle",
      [](f3d::animation& anim, f3d::animation::Direction dir)
      {
        auto warnings = pybind11::module::import("warnings");
        auto builtins = pybind11::module::import("builtins");
        warnings.attr("warn")("toggle(direction) is deprecated, use toggle() instead.",
          builtins.attr("DeprecationWarning"));

        anim.toggle(dir);
      })
    .def("start",
      [](f3d::animation& anim, f3d::animation::Direction dir)
      {
        auto warnings = pybind11::module::import("warnings");
        auto builtins = pybind11::module::import("builtins");
        warnings.attr("warn")("start(direction) is deprecated, use start() instead.",
          builtins.attr("DeprecationWarning"));

        anim.start(dir);
      })
    .def("get_direction",
      [](f3d::animation& anim)
      {
        auto warnings = pybind11::module::import("warnings");
        auto builtins = pybind11::module::import("builtins");
        warnings.attr("warn")("start(direction) is deprecated, use start() instead.",
          builtins.attr("DeprecationWarning"));

        return anim.getDirection();
      });

// Pop back deprecation warnings
#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#elif defined(_MSC_VER)
#pragma warning(pop, 0)
#endif

  // f3d::scene
  py::class_<f3d::scene, std::unique_ptr<f3d::scene, py::nodelete>> scene(module, "Scene");
  scene //
    .def_property_readonly(
      "animation", &f3d::scene::getAnimation, py::return_value_policy::reference)
    .def("supports", py::overload_cast<const std::filesystem::path&>(&f3d::scene::supports),
      "Check if the provided file path is supported", py::arg("file_path"))
    .def(
      "supports",
      [](f3d::scene& scene, py::bytes buffer) -> f3d::file_availability
      {
        std::string_view sv(buffer);
        return scene.supports(reinterpret_cast<const std::byte*>(sv.data()), sv.size());
      },
      "Check if the provided memory buffer is supported", py::arg("buffer"), py::prepend())
    .def("clear", &f3d::scene::clear)
    .def("get_added_files", &f3d::scene::getAddedFiles,
      "Return the list of files currently added to the scene")
    .def("add", py::overload_cast<const std::filesystem::path&>(&f3d::scene::add),
      "Add a file the scene", py::arg("file_path"))
    .def("add", py::overload_cast<const std::vector<std::filesystem::path>&>(&f3d::scene::add),
      "Add multiple filepaths to the scene", py::arg("file_path_vector"))
    .def("add", py::overload_cast<const std::vector<std::string>&>(&f3d::scene::add),
      "Add multiple filenames to the scene", py::arg("file_name_vector"))
    .def("add", py::overload_cast<const f3d::mesh_t&>(&f3d::scene::add),
      "Add a surfacic mesh from memory into the scene", py::arg("mesh"))
    .def("add", py::overload_cast<std::shared_ptr<f3d::mesh_view>>(&f3d::scene::add),
      "Add a surfacic mesh view from memory into the scene", py::arg("mesh"))
    .def(
      "add",
      [](f3d::scene& scene, const py::bytes& buffer)
      {
        const std::string_view sv(buffer);
        scene.add(reinterpret_cast<const std::byte*>(sv.data()), sv.size());
      },
      "Add a memory buffer containing a file the scene", py::arg("buffer"), py::prepend())
    .def("add_light", &f3d::scene::addLight, "Add a light to the scene", py::arg("light_state"))
    .def(
      "remove_light", &f3d::scene::removeLight, "Remove a light from the scene", py::arg("index"))
    .def("update_light", &f3d::scene::updateLight, "Update a light in the scene", py::arg("index"),
      py::arg("light_state"))
    .def("get_light", &f3d::scene::getLight, "Get a light from the scene", py::arg("index"))
    .def("get_light_count", &f3d::scene::getLightCount, "Get the number of lights in the scene")
    .def("remove_all_lights", &f3d::scene::removeAllLights, "Remove all lights from the scene")
    .def("get_scene_hierarchy", &f3d::scene::getSceneHierarchy,
      "Return the scene hierarchy of all added files, in depth-first pre-order")
    .def("set_node_visibility", &f3d::scene::setNodeVisibility,
      "Set the visibility of a scene hierarchy node and of its subtree", py::arg("node_id"),
      py::arg("visible"))
    .def("get_scene_info", &f3d::scene::getSceneInfo,
      "Return information about the contents of the scene");

  // f3d::camera_state_t
  py::class_<f3d::camera_state_t>(module, "CameraState")
    .def(py::init<>())
    .def(py::init<const f3d::point3_t&, const f3d::point3_t&, const f3d::vector3_t&,
           const f3d::angle_deg_t&>(),
      py::arg("position") = f3d::point3_t({ 0., 0., 1. }),
      py::arg("focal_point") = f3d::point3_t({ 0., 0., 0. }),
      py::arg("view_up") = f3d::vector3_t({ 0, 1, 0 }), py::arg("view_angle") = 30.)
    .def_readwrite("position", &f3d::camera_state_t::position)
    .def_readwrite("focal_point", &f3d::camera_state_t::focalPoint)
    .def_readwrite("view_up", &f3d::camera_state_t::viewUp)
    .def_readwrite("view_angle", &f3d::camera_state_t::viewAngle);

  // f3d::camera
  py::class_<f3d::camera, std::unique_ptr<f3d::camera, py::nodelete>> camera(module, "Camera");
  camera //
    .def_property(
      "position", [](f3d::camera& cam) { return cam.getPosition(); }, &f3d::camera::setPosition)
    .def_property(
      "focal_point", [](f3d::camera& cam) { return cam.getFocalPoint(); },
      &f3d::camera::setFocalPoint)
    .def_property(
      "view_up", [](f3d::camera& cam) { return cam.getViewUp(); }, &f3d::camera::setViewUp)
    .def_property(
      "view_angle", [](f3d::camera& cam) { return cam.getViewAngle(); }, &f3d::camera::setViewAngle)
    .def_property(
      "state", [](f3d::camera& cam) { return cam.getState(); }, &f3d::camera::setState)
    .def("dolly", &f3d::camera::dolly)
    .def("pan", &f3d::camera::pan, py::arg("right"), py::arg("up"), py::arg("forward") = 0.0)
    .def("zoom", &f3d::camera::zoom)
    .def("roll", &f3d::camera::roll)
    .def("azimuth", &f3d::camera::azimuth)
    .def("yaw", &f3d::camera::yaw)
    .def("elevation", &f3d::camera::elevation)
    .def("pitch", &f3d::camera::pitch)
    .def("set_current_as_default", &f3d::camera::setCurrentAsDefault)
    .def("reset_to_default", &f3d::camera::resetToDefault)
    .def("reset_to_bounds", &f3d::camera::resetToBounds, py::arg("zoom_factor") = 0.9);

  // f3d::window
  py::class_<f3d::window, std::unique_ptr<f3d::window, py::nodelete>> window(module, "Window");

  py::enum_<f3d::window::Type>(window, "Type")
    .value("NONE", f3d::window::Type::NONE)
    .value("EXTERNAL", f3d::window::Type::EXTERNAL)
    .value("GLX", f3d::window::Type::GLX)
    .value("WGL", f3d::window::Type::WGL)
    .value("COCOA", f3d::window::Type::COCOA)
    .value("EGL", f3d::window::Type::EGL)
    .value("OSMESA", f3d::window::Type::OSMESA)
    .value("UNKNOWN", f3d::window::Type::UNKNOWN)
    .export_values();

  window //
    .def_property_readonly("type", &f3d::window::getType)
    .def_property_readonly("offscreen", &f3d::window::isOffscreen)
    .def_property_readonly("camera", &f3d::window::getCamera, py::return_value_policy::reference)
    .def_property(
      "size", [](const f3d::window& win) { return win.getSize(); },
      [](f3d::window& win, std::pair<int, int> wh) { win.setSize(wh.first, wh.second); })
    .def_property("width", &f3d::window::getWidth,
      [](f3d::window& win, int w) { win.setSize(w, win.getHeight()); })
    .def_property("height", &f3d::window::getHeight,
      [](f3d::window& win, int h) { win.setSize(win.getWidth(), h); })
    .def_property(
      "position", [](const f3d::window& win) { return win.getPosition(); },
      [](f3d::window& win, std::pair<int, int> xy) { win.setPosition(xy.first, xy.second); })
    .def_property("left", &f3d::window::getLeft,
      [](f3d::window& win, int x) { win.setPosition(x, win.getTop()); })
    .def_property("top", &f3d::window::getTop,
      [](f3d::window& win, int y) { win.setPosition(win.getLeft(), y); })
    .def("render", &f3d::window::render, "Render the window")
    .def("render_to_image", &f3d::window::renderToImage, "Render the window to an image",
      py::arg("no_background") = false)
    .def(
      "get_video_frame", &f3d::window::getVideoFrame, "Get the current video frame of the window")
    .def("set_icon", &f3d::window::setIcon,
      "Set the icon of the window using a memory buffer representing a PNG file")
    .def("set_window_name", &f3d::window::setWindowName, "Set the window name")
    .def("get_world_from_display", &f3d::window::getWorldFromDisplay,
      "Get world coordinate point from display coordinate")
    .def("get_display_from_world", &f3d::window::getDisplayFromWorld,
      "Get display coordinate point from world coordinate")
    .def("get_dpi_scale", &f3d::window::getDPIScale, "Get the DPI scale of the window")
    .def("set_use_hdri_cache", &f3d::window::setUseHDRICache,
      "Enable or disable the use of HDRI cache")
    .def("set_shader_uniforms", &f3d::window::setShaderUniforms,
      "Set the values of the custom uniforms of the final shader, as a dict of uniform name to "
      "a list of 1 to 4 floats",
      py::arg("uniforms"));

  // libInformation
  py::class_<f3d::engine::libInformation>(module, "LibInformation")
    .def_readonly("version", &f3d::engine::libInformation::Version)
    .def_readonly("version_full", &f3d::engine::libInformation::VersionFull)
    .def_readonly("build_date", &f3d::engine::libInformation::BuildDate)
    .def_readonly("build_system", &f3d::engine::libInformation::BuildSystem)
    .def_readonly("compiler", &f3d::engine::libInformation::Compiler)
    .def_readonly("modules", &f3d::engine::libInformation::Modules)
    .def_readonly("vtk_version", &f3d::engine::libInformation::VTKVersion)
    .def_readonly("copyrights", &f3d::engine::libInformation::Copyrights)
    .def_readonly("license", &f3d::engine::libInformation::License);

  // readerInformation
  py::class_<f3d::engine::readerInformation>(module, "ReaderInformation")
    .def_readonly("name", &f3d::engine::readerInformation::Name)
    .def_readonly("description", &f3d::engine::readerInformation::Description)
    .def_readonly("extensions", &f3d::engine::readerInformation::Extensions)
    .def_readonly("mime_types", &f3d::engine::readerInformation::MimeTypes)
    .def_readonly("plugin_name", &f3d::engine::readerInformation::PluginName)
    .def_readonly("has_scene_reader", &f3d::engine::readerInformation::HasSceneReader)
    .def_readonly("has_geometry_reader", &f3d::engine::readerInformation::HasGeometryReader);

  // f3d::engine
  py::class_<f3d::engine> engine(module, "Engine");

  py::class_<f3d::engine::state>(engine, "State")
    .def_static("from_string", &f3d::engine::state::fromString, "Build a state from a JSON string",
      py::arg("content"))
    .def_static("from_file", &f3d::engine::state::fromFile, "Build a state from a JSON statefile",
      py::arg("file_path"))
    .def_static("from_clipboard", &f3d::engine::state::fromClipboard,
      "Build a state from the JSON content of the system clipboard")
    .def("to_string", &f3d::engine::state::toString, "Return the state as a JSON string")
    .def("to_file", &f3d::engine::state::toFile, "Write the state as a JSON statefile",
      py::arg("file_path"))
    .def(
      "to_clipboard", &f3d::engine::state::toClipboard, "Copy the state into the system clipboard");

  engine //
    .def_static("create", &f3d::engine::create, "Create an engine with a automatic window",
      py::arg("offscreen") = false)
    .def_static("create_none", &f3d::engine::createNone, "Create an engine with no window")
    .def_static(
      "create_glx", &f3d::engine::createGLX, "Create an engine with an GLX window (Linux only)")
    .def_static(
      "create_wgl", &f3d::engine::createWGL, "Create an engine with an WGL window (Windows only)")
    .def_static(
      "create_cocoa", &f3d::engine::createCOCOA, "Create an engine with an COCOA window (Mac only)")
    .def_static("create_egl", &f3d::engine::createEGL,
      "Create an engine with an EGL window (Windows/Linux only)")
    .def_static("create_osmesa", &f3d::engine::createOSMesa,
      "Create an engine with an OSMesa window (Windows/Linux only)")
    .def_static(
      "create_external",
      [](const py::object& py_get_proc)
      {
        const f3d::context::function func = [py_get_proc](const char* name) -> f3d::context::fptr
        {
          const uintptr_t addr = py::int_(py_get_proc(py::bytes(name)));
          return reinterpret_cast<f3d::context::fptr>(addr);
        };
        return f3d::engine::createExternal(func);
      },
      py::arg("get_proc_address"),
      "Create an engine with an existing context via a get_proc_address callback")
    .def_static("create_external_glx", &f3d::engine::createExternalGLX,
      "Create an engine with an existing GLX context (Linux only)")
    .def_static("create_external_wgl", &f3d::engine::createExternalWGL,
      "Create an engine with an existing WGL context (Windows only)")
    .def_static("create_external_cocoa", &f3d::engine::createExternalCOCOA,
      "Create an engine with an existing COCOA context (macOS only)")
    .def_static("create_external_egl", &f3d::engine::createExternalEGL,
      "Create an engine with an existing EGL context (Windows/Linux only)")
    .def_static("create_external_osmesa", &f3d::engine::createExternalOSMesa,
      "Create an engine with an existing OSMesa context (Windows/Linux only)")
    .def_property("cache_path", &f3d::engine::getCachePath,
      [](f3d::engine& eng, const std::filesystem::path& path) { eng.setCachePath(path); })
    .def_property("options", &f3d::engine::getOptions,
      py::overload_cast<const f3d::options&>(&f3d::engine::setOptions),
      py::return_value_policy::reference)
    .def_property_readonly("window", &f3d::engine::getWindow, py::return_value_policy::reference)
    .def_property_readonly("scene", &f3d::engine::getScene, py::return_value_policy::reference)
    .def_property_readonly(
      "interactor", &f3d::engine::getInteractor, py::return_value_policy::reference)
    .def("dump", &f3d::engine::dump, "Capture the engine state into a State")
    .def("load", &f3d::engine::load, "Restore the engine from a State", py::arg("state"),
      py::return_value_policy::reference)
    .def_static("load_plugin", &f3d::engine::loadPlugin, "Load a plugin")
    .def_static(
      "autoload_plugins", &f3d::engine::autoloadPlugins, "Automatically load internal plugins")
    .def_static("get_plugins_list", &f3d::engine::getPluginsList)
    .def_static("get_lib_info", &f3d::engine::getLibInfo, py::return_value_policy::reference)
    .def_static("get_readers_info", &f3d::engine::getReadersInfo)
    .def_static("get_rendering_backend_list", &f3d::engine::getRenderingBackendList)
    .def_static("set_reader_option",
      [](const std::string& name, const std::string& value)
      {
        try
        {
          f3d::engine::setReaderOption(name, value);
        }
        catch (const f3d::options::inexistent_exception&)
        {
          throw py::key_error(name);
        }
      })
    .def_static("get_all_reader_option_names", &f3d::engine::getAllReaderOptionNames);

  // f3d::log
  py::class_<f3d::log> log(module, "Log");

  py::enum_<f3d::log::VerboseLevel>(log, "VerboseLevel")
    .value("DEBUG", f3d::log::VerboseLevel::DEBUG)
    .value("INFO", f3d::log::VerboseLevel::INFO)
    .value("WARN", f3d::log::VerboseLevel::WARN)
    .value("ERROR", f3d::log::VerboseLevel::ERROR)
    .value("QUIET", f3d::log::VerboseLevel::QUIET)
    .export_values();

  auto forwardWrapper = [](const f3d::log::forward_fn_t& callback) { f3d::log::forward(callback); };

  module.add_object("forwardcleanup",
    py::capsule(&forwardWrapper, nullptr, [](PyObject*) { f3d::log::forward(nullptr); }));

  log //
    .def_static("set_verbose_level", &f3d::log::setVerboseLevel, py::arg("level"),
      py::arg("force_std_err") = false)
    .def_static("get_verbose_level", &f3d::log::getVerboseLevel)
    .def_static("set_use_coloring", &f3d::log::setUseColoring)
    .def_static("print", [](f3d::log::VerboseLevel& level, const std::string& message)
      { f3d::log::print(level, message); })
    .def_static("forward", forwardWrapper, py::arg("callback"));
}
