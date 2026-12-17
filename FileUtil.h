// =====================================================================
//  FileUtil.h  -  list the files and folders inside a folder.
//  IMPORTANT: this header must be included BEFORE glad/GLFW (main.cpp does it).
// =====================================================================
#pragma once
#include <string>
#include <vector>
#include <algorithm>
#include <fstream>

#ifdef _WIN32
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #include <windows.h>
#else
  #include <dirent.h>
  #include <sys/stat.h>
#endif

// Fills 'files' and 'dirs' (names only, sorted). Both stay empty if the folder does not exist.
inline void listDir(const std::string& folder, std::vector<std::string>& files, std::vector<std::string>& dirs)
{
    files.clear();
    dirs.clear();
#ifdef _WIN32
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((folder + "/*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do
    {
        std::string name = fd.cFileName;
        if (name == "." || name == "..") continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) dirs.push_back(name);
        else files.push_back(name);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
#else
    DIR* d = opendir(folder.c_str());
    if (!d) return;
    struct dirent* e;
    while ((e = readdir(d)) != NULL)
    {
        std::string name = e->d_name;
        if (name == "." || name == "..") continue;
        struct stat st;
        if (stat((folder + "/" + name).c_str(), &st) == 0 && S_ISDIR(st.st_mode)) dirs.push_back(name);
        else files.push_back(name);
    }
    closedir(d);
#endif
    std::sort(files.begin(), files.end());
    std::sort(dirs.begin(), dirs.end());
}

inline long fileSizeBytes(const std::string& path)
{
    std::ifstream f(path.c_str(), std::ios::binary | std::ios::ate);
    if (!f) return -1;
    return (long)f.tellg();
}
