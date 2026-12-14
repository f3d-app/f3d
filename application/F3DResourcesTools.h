/**
 * @class   F3DResourcesTools
 * @brief   A namespace used to find and read colormap, opacity map and shader files
 *
 */

#ifndef F3DResourcesTools_h
#define F3DResourcesTools_h

#include "types.h"

#include <filesystem>
#include <string>
#include <vector>

namespace F3DResourcesTools
{
/**
 * Find an image file from a path, a file name or a file stem, returns an empty path if not found.
 */
std::filesystem::path FindImage(const std::string& str);

/**
 * Read the full content of a colormap file, returns an empty colormap on failure.
 */
f3d::colormap_t ReadColorMap(const std::filesystem::path& path);

/**
 * Read the full content of an opacity map file, returns an empty vector on failure.
 */
std::vector<double> ReadOpacity(const std::filesystem::path& path);

/**
 * Find a shader file from a path, a file name or a file stem, returns an empty path if not found.
 */
std::filesystem::path FindShader(const std::string& str);

/**
 * Read the full content of a shader file, returns an empty string on failure.
 */
std::string ReadShader(const std::filesystem::path& path);
}

#endif
