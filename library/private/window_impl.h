/**
 * @class   window_impl
 * @brief   A concrete implementation of window
 *
 * A concrete implementation of window that can provide a window to render into.
 * It also defined implementation only API used by the libf3d.
 * See window.h for the class documentation
 */

#ifndef f3d_window_impl_h
#define f3d_window_impl_h

#include "context.h"
#include "interactor_impl.h"
#include "log.h"
#include "window.h"

#include <filesystem>
#include <memory>
#include <optional>

class vtkRenderWindow;
class vtkF3DMetaImporter;
class vtkF3DRenderer;
namespace f3d
{
class options;

namespace detail
{
class window_impl : public window
{
public:
  /**
   * Create the internal vtkRenderWindow using the offscreen param
   * and store option ref for later usage
   */
  window_impl(const options& options, const std::optional<Type>& type, bool offscreen,
    const context::function& getProcAddress, std::string_view id = "");
  /**
   * Default destructor
   */
  ~window_impl() override;

  ///@{
  /**
   * Documented public API
   */
  Type getType() override;
  bool isOffscreen() override;
  double getDPIScale() override;
  camera& getCamera() override;
  bool render() override;
  image renderToImage(bool noBackground = false) override;
  std::shared_ptr<video_frame> getVideoFrame() override;
  int getWidth() const override;
  int getHeight() const override;
  window& setSize(int width, int height) override;
  std::pair<int, int> getSize() const override;
  window& setPosition(int x, int y) override;
  std::pair<int, int> getPosition() const override;
  int getLeft() const override;
  int getTop() const override;
  window& setIcon(const unsigned char* icon, size_t iconSize) override;
  window& setWindowName(std::string_view windowName) override;
  point3_t getWorldFromDisplay(const point3_t& displayPoint) const override;
  point3_t getDisplayFromWorld(const point3_t& worldPoint) const override;
  window& setUseHDRICache(bool use) override;
  window& setShaderUniforms(const std::map<std::string, std::vector<float>>& uniforms) override;
  ///@}

  /**
   * Implementation only API.
   * Initialize the renderer by clearing it of all actors.
   */
  void Initialize();

  /**
   * Implementation only API.
   * Initialize the camera to a default position and set the up direction.
   */
  void InitializeUpDirection();

  /**
   * Implementation only API.
   * Set the importer on the internal renderer
   */
  void SetImporter(vtkF3DMetaImporter* importer);

  /**
   * Implementation only API.
   * Use all the rendering related options to update the configuration of the window
   * and the rendering stack below.
   * This is called automatically when calling scene::add and window::render but can also be called
   * manually when needed. Return true on success, false otherwise.
   */
  void UpdateDynamicOptions();

  /**
   * Implementation only API.
   * Update the visibility of actors in the renderer based on the scene hierarchy
   * visibility selection.
   */
  void UpdateActorsVisibility();

  /**
   * Implementation only API.
   * Print scene description to log using provided verbose level
   */
  void PrintSceneDescription(log::VerboseLevel level);

  /**
   * Implementation only API.
   * Print coloring description to log using provided verbose level if available
   */
  void PrintColoringDescription(log::VerboseLevel level);

  /**
   * Implementation only API.
   * Get a pointer to the internal vtkRenderWindow
   */
  virtual vtkRenderWindow* GetRenderWindow();

  /**
   * Implementation only API.
   * Set the cache path.
   */
  void SetCachePath(const std::filesystem::path& cachePath);

  /**
   * Implementation only API.
   * Get the cache path, empty if it could not be recovered.
   */
  [[nodiscard]] std::filesystem::path GetCachePath() const;

  /**
   * Implementation only API.
   * Set the resources path.
   */
  void SetResourcesPath(const std::filesystem::path& resourcesPath);

  /**
   * Implementation only API.
   * Get the resources path, empty if it has not been set.
   */
  [[nodiscard]] std::filesystem::path GetResourcesPath() const;

  /**
   * Implementation only API.
   * Set the interactor to use when recovering bindings documentation.
   */
  void SetInteractor(interactor_impl* interactor);

  /**
   * Trigger a render only of the UI
   * Does nothing if F3D_MODULE_UI is OFF
   */
  void RenderUIOnly();

  /**
   * Implementation only API.
   * Get the internal renderer
   */
  [[nodiscard]] vtkF3DRenderer* GetRenderer() const;

private:
  class internals;
  std::unique_ptr<internals> Internals;
};
}
}

#endif
