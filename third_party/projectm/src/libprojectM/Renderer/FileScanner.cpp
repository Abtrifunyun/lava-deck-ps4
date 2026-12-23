#include "FileScanner.hpp"

#include "Utils.hpp"

#include <algorithm>
#include <cctype>

#ifdef __PS4__
#include <dirent.h>
#include <sys/stat.h>
#endif

// Fall back to boost if compiler doesn't support C++17
#include PROJECTM_FILESYSTEM_INCLUDE
using namespace PROJECTM_FILESYSTEM_NAMESPACE::filesystem;

namespace libprojectM {
namespace Renderer {

FileScanner::FileScanner(const std::vector<std::string>& rootDirs, std::vector<std::string>& extensions)
    : _rootDirs(rootDirs)
    , _extensions(extensions)
{
    // Convert all extensions to lower-case.
    for (auto& extension : _extensions)
    {
        Utils::ToLowerInPlace(extension);
    }
}

#ifdef __PS4__
static void ScanFolder(const std::string& folder, const std::vector<std::string>& extensions, FileScanner::ScanCallback& callback, int depth)
{
    DIR* dir = opendir(folder.c_str());
    if (dir == nullptr)
    {
        return;
    }
    while (struct dirent* entry = readdir(dir))
    {
        std::string name = entry->d_name;
        if (name.empty() || name[0] == '.')
        {
            continue;
        }
        std::string full = folder + "/" + name;
        struct stat info{};
        if (stat(full.c_str(), &info) != 0)
        {
            continue;
        }
        if (S_ISDIR(info.st_mode))
        {
            if (depth < 4)
            {
                ScanFolder(full, extensions, callback, depth + 1);
            }
            continue;
        }
        auto dot = name.rfind('.');
        if (dot == std::string::npos)
        {
            continue;
        }
        if (std::find(extensions.begin(), extensions.end(), Utils::ToLower(name.substr(dot))) != extensions.end())
        {
            callback(full, name.substr(0, dot));
        }
    }
    closedir(dir);
}

void FileScanner::Scan(ScanCallback callback)
{
    for (const auto& currentPath : _rootDirs)
    {
        ScanFolder(currentPath, _extensions, callback, 0);
    }
}
#else
void FileScanner::Scan(ScanCallback callback)
{
    for (const auto& currentPath : _rootDirs)
    {
        try
        {
            path basePath(currentPath);

            if (!exists(basePath))
            {
                continue;
            }

            // Resolve any symlinks first, so we can check the type.
            while (is_symlink(basePath))
            {
                basePath = read_symlink(basePath);
            }

            // Skip regular files and other stuff
            if (!is_directory(basePath))
            {
                continue;
            }

            for (const auto& entry : recursive_directory_iterator(basePath))
            {
                // Skip files without extensions and everything that's not a normal file.
#ifdef PROJECTM_FILESYSTEM_USE_BOOST
                if (!entry.path().has_extension() || (entry.status().type() != file_type::symlink_file && entry.status().type() != file_type::regular_file))
#else
                if (!entry.path().has_extension() || (is_symlink(entry.status()) && is_regular_file(entry.status())))
#endif
                {
                    continue;
                }

                // Match the lower-case extension of the file with the provided list of valid extensions.
                auto extension = Utils::ToLower(entry.path().extension().string());
                if (std::find(_extensions.begin(), _extensions.end(), extension) != _extensions.end())
                {
                    callback(entry.path().string(), entry.path().stem().string());
                }
            }
        }
        catch (filesystem_error&)
        {
            // ToDo: Log error. We ignore it for now.
        }
        catch (std::exception&)
        {
            // ToDo: Log error. We ignore it for now.
        }
    }
}
#endif

} // namespace Renderer
} // namespace libprojectM
