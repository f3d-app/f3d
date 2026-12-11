#include <engine.h>
#include <scene.h>

#include <cstdint>
#include <filesystem>
#include <fstream>

namespace
{
class TempGltf
{
public:
  explicit TempGltf(const std::uint8_t* data, std::size_t size)
  {
    static std::uint64_t index = 0;
    this->Path = std::filesystem::temp_directory_path() /
      ("f3d-fuzz-gltf-" + std::to_string(++index) + ".gltf");

    std::ofstream out(this->Path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(data), static_cast<std::streamsize>(size));
  }

  ~TempGltf()
  {
    std::error_code error;
    std::filesystem::remove(this->Path, error);
  }

  TempGltf(const TempGltf&) = delete;
  TempGltf& operator=(const TempGltf&) = delete;

  const std::filesystem::path& GetPath() const
  {
    return this->Path;
  }

private:
  std::filesystem::path Path;
};

void EnsurePlugins()
{
  static const bool loaded = []()
  {
    f3d::engine::autoloadPlugins();
    return true;
  }();
  (void)loaded;
}
}

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size)
{
  EnsurePlugins();

  const TempGltf file(data, size);
  try
  {
    f3d::engine engine = f3d::engine::createNone();
    engine.getScene().add(file.GetPath());
  }
  catch (const f3d::scene::load_failure_exception&)
  {
  }
  return 0;
}
