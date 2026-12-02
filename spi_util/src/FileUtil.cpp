/*

    Sartorial Programming Interface (SPI) runtime libraries
    Copyright (C) 2012-2023 Sartorial Programming Ltd.

    This library is free software; you can redistribute it and/or
    modify it under the terms of the GNU Lesser General Public
    License as published by the Free Software Foundation; either
    version 2.1 of the License, or (at your option) any later version.

    This library is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
    Lesser General Public License for more details.

    You should have received a copy of the GNU Lesser General Public
    License along with this library; if not, write to the Free Software
    Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301
    USA

*/
#include "FileUtil.hpp"
#include "StringUtil.hpp"
#include "RuntimeError.hpp"
#include "Utils.hpp"

#include <spi_boost/shared_ptr.hpp>

#include <stdarg.h>

#include <algorithm>
#include <sstream>
#include <vector>
#include <system_error>
#include <cerrno>
#include <sys/stat.h>

#ifdef _MSC_VER
#include <direct.h>
#define stat _stat

#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <tchar.h>
#include <stdio.h>
#include <strsafe.h>

#else
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
#include "DateUtil.hpp"
#endif

#include <iostream>
#include <fstream>


#define BEGIN_ANONYMOUS_NAMESPACE namespace {
#define END_ANONYMOUS_NAMESPACE }

SPI_UTIL_NAMESPACE

namespace path
{
    BEGIN_ANONYMOUS_NAMESPACE
    bool isAbsolutePath(const std::string& path)
    {
#ifdef _MSC_VER
        if (path.length() >= 2)
            return path[1] == ':';
        return false;
#else
        if (path.length() >= 1)
            return path[0] == '/';
        return false;
#endif
    }
    END_ANONYMOUS_NAMESPACE

    std::string getcwd()
    {
#ifdef _MSC_VER
        char* cwd = _getcwd(NULL, 0);
#else
        char* cwd = ::getcwd(NULL, 0);
#endif
        if (!cwd)
        {
            throw RuntimeError("getcwd failed");
        }
        std::string out(cwd);
        free(cwd);
        return out;
    }

    std::string dirname(const std::string& path)
    {
        std::string work = posix(path);
        size_t pos = work.find_last_of('/');
        if (pos == std::string::npos)
        {
            return "";
        }
        if (pos == 0)
        {
            // there is a difference between /fn and fn
            // the first case fn is in the top level directory
            // the second case fn is in the current directory
            return "/";
        }
        return work.substr(0,pos);
    }

    std::string basename(const std::string& path)
    {
        std::string work = posix(path);
        size_t pos = work.find_last_of('/');
        if (pos == std::string::npos)
            return work;
        return work.substr(pos+1);
    }

    std::string join(const char* path, ...)
    {
        va_list args;
        std::ostringstream ostr;

        const char* sep = "";
        if (*path)
        {
            ostr << path;
            sep = "/";
        }
        va_start (args, path);
        while (true)
        {
            const char* name = va_arg(args, const char*);
            if (!name)
                break;

            if (*name)
            {
                ostr << sep << name;
                sep = "/";
            }
        }
        va_end(args);

        return ostr.str();
    }

    std::string posix(const std::string& path)
    {
        std::string result(path);
        replace(result.begin(), result.end(), '\\', '/');
        return result;
    }

    std::string win32(const std::string & path)
    {
        std::string result(path);
        replace(result.begin(), result.end(), '/', '\\');
        return result;
    }

    namespace
    {
        const std::string HTTP("http:");
        const std::string HTTPS("https:");
    }

    std::string convert(const std::string & path)
    {
        if ((path.substr(0, 5) == HTTP) ||
            (path.substr(0, 6) == HTTPS))
        {
            return posix(path);
        }
            
#ifdef _MSC_VER
        return win32(path);
#else
        return posix(path);
#endif
    }

    char dirsep()
    {
#ifdef _MSC_VER
        return '\\';
#else
        return '/';
#endif
    }

    std::string normpath(const std::string& path)
    {
        std::vector<std::string> oldParts = StringSplit(posix(path), '/');
        std::vector<std::string> newParts;

        for (size_t i = 0; i < oldParts.size(); ++i)
        {
            const std::string& part = oldParts[i];
            if (part == ".")
                continue;
            if (part == ".." && newParts.size() > 0 && newParts.back() != "..")
                newParts.pop_back();
            else
                newParts.push_back(part);
        }
        return StringJoin("/", newParts);
    }

    /**
     * Returns the absolute path of a file. Essentially this gives the
     * same answer as joining the current working directory with the path
     * and using normpath on the result.
     */
    std::string abspath(const std::string& path)
    {
        if (isAbsolutePath(path))
            return normpath(path);

        std::string cwd = getcwd();
        std::string ffn = join(cwd.c_str(), path.c_str(), 0);
        return normpath(ffn);
    }

    /**
     * Assuming we are currently in directory dn, this function returns
     * the relative path to get to the path described by path.
     */
    std::string relativePath(
        const std::string& in_path,
        const std::string& in_dnFrom)
    {
        // first we must make the inputs into absolute paths
        std::string path   = abspath(in_path);
        std::string dnFrom = abspath(in_dnFrom);

        std::string dnTo = spi_util::path::dirname(path);

        std::vector<std::string> fromParts = StringSplit(dnFrom, '/');
        std::vector<std::string> toParts   = StringSplit(dnTo, '/');

        size_t common = 0;
        while (common < fromParts.size() && common < toParts.size())
        {
            if (fromParts[common] == toParts[common])
                ++common;
            else
                break;
        }

        std::vector<std::string> relativePath;

        for (size_t i = common; i < fromParts.size(); ++i)
            relativePath.push_back("..");

        for (size_t i = common; i < toParts.size(); ++i)
        {
            if (toParts[i].length() > 0)
                relativePath.push_back(toParts[i]);
        }

        relativePath.push_back(spi_util::path::basename(path));

        return StringJoin("/", relativePath);
    }

    bool isdir(const std::string& path)
    {
        struct stat statResult;
        if (stat(path.c_str(), &statResult) == 0)
        {
            if (statResult.st_mode & S_IFDIR)
                return true;
        }
        return false;
    }

    bool isfile(const std::string& path)
    {
        struct stat statResult;
        if (stat(path.c_str(), &statResult) == 0)
        {
            if (statResult.st_mode & S_IFREG)
                return true;
        }
        return false;
    }

} // end of namespace path

/**
 * Returns the last update time for a file in universal time.
 *
 * The integer component matches the date serial number used within DateUtil.hpp
 *
 * Returns 0 if the file does not exist.
 */
#ifdef _MSC_VER

static double DaysFromFileTime(const FILETIME& ft)
{
    ULARGE_INTEGER value;
    value.LowPart = ft.dwLowDateTime;
    value.HighPart = ft.dwHighDateTime;
    return (double)value.QuadPart / 1e7 / (60 * 60 * 24);   // 100 ns ticks since 1601-01-01
}

double FileLastUpdateTime(const std::string& fn)
{
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!GetFileAttributesExA(fn.c_str(), GetFileExInfoStandard, &data))
        return 0.0; // as promised
    return DaysFromFileTime(data.ftLastWriteTime);
}

#else

namespace {

    double DaysFromStat(const struct stat& buf)
    {
        static const int epoch = YMDToDate(1970, 1, 1);
#ifdef __APPLE__
        double seconds = (double)buf.st_mtimespec.tv_sec + buf.st_mtimespec.tv_nsec / 1e9;
#else
        double seconds = (double)buf.st_mtim.tv_sec + buf.st_mtim.tv_nsec / 1e9;
#endif
        return epoch + seconds / (60 * 60 * 24);
    }

} // end of anonymous namespace

double FileLastUpdateTime(const std::string& fn)
{
    struct stat buf;
    if (stat(fn.c_str(), &buf) != 0)
        return 0.0;

    return DaysFromStat(buf);
}

#endif

BEGIN_ANONYMOUS_NAMESPACE

// operating system calls only: open, fstat, read, close
//
// fstat on the open file gives us the size and (optionally) the last update
// time without a second look-up of the file by name - on network file systems
// each look-up by name is a round trip to the server

#ifndef _MSC_VER

std::string FileReadContentsPOSIX(const char* filename, double* lastUpdateTime)
{
    int fd = open(filename, O_RDONLY | O_CLOEXEC);
    if (fd < 0)
    {
        SPI_UTIL_THROW_RUNTIME_ERROR("Could not open filename " << filename);
    }

    std::string contents;
    try
    {
        struct stat buf;
        if (fstat(fd, &buf) != 0)
            SPI_UTIL_THROW_RUNTIME_ERROR("Could not get file status for " << filename);

        if (lastUpdateTime)
            *lastUpdateTime = DaysFromStat(buf);

        size_t size = buf.st_size > 0 ? (size_t)buf.st_size : 0;
        contents.resize(size);
        size_t pos = 0;
        while (true)
        {
            if (pos == contents.size())
            {
                // file might have grown since we called fstat - keep reading until EOF
                contents.resize(pos + 4096);
            }

            ssize_t n = read(fd, &contents[pos], contents.size() - pos);
            if (n < 0)
            {
                if (errno == EINTR)
                    continue;
                SPI_UTIL_THROW_RUNTIME_ERROR("Could not read filename " << filename);
            }
            if (n == 0)
                break; // EOF

            pos += (size_t)n;
        }
        contents.resize(pos);
    }
    catch (...)
    {
        close(fd);
        throw;
    }
    close(fd);
    return contents;
}

#endif

std::string FileReadContentsC(const char* filename)
{
    FILE* fp = fopen(filename, "rb");
    if (!fp)
    {
        SPI_UTIL_THROW_RUNTIME_ERROR("Could not open filename " << filename);
    }
    std::string contents;
    fseek(fp, 0, SEEK_END);
    contents.resize(ftell(fp));
    rewind(fp);
    size_t size = fread(&contents[0], 1, contents.size(), fp);
    fclose(fp);
    return contents;
}

std::string FileReadContentsCPP(const char* filename)
{
    std::ifstream fp(filename, std::ios::in | std::ios::binary);
    if (!fp)
    {
        SPI_UTIL_THROW_RUNTIME_ERROR("Could not open filename " << filename);
    }
    std::string contents;
    fp.seekg(0, std::ios::end);
    contents.resize(IntegerCast<size_t>(fp.tellg()));
    fp.seekg(0, std::ios::beg);
    fp.read(&contents[0], contents.size());
    fp.close();
    return contents;
}

std::string FileReadContentsIterator(const char* filename)
{
    std::ifstream fp(filename, std::ios::in | std::ios::binary);
    if (!fp)
    {
        SPI_UTIL_THROW_RUNTIME_ERROR("Could not open filename " << filename);
    }
    return std::string(std::istreambuf_iterator<char>(fp), std::istreambuf_iterator<char>());
}

std::string FileReadContentsRdbuf(const char* filename)
{
    std::ifstream fp(filename, std::ios::in | std::ios::binary);
    if (!fp)
    {
        SPI_UTIL_THROW_RUNTIME_ERROR("Could not open filename " << filename);
    }
    std::ostringstream contents;
    contents << fp.rdbuf();
    fp.close();
    return contents.str();
}

END_ANONYMOUS_NAMESPACE

std::string FileReadContents(
    const char* filename,
    FileReadMethod method,
    double* lastUpdateTime)
{
    SPI_UTIL_PRE_CONDITION(filename);

    if (method == FILE_READ_METHOD_DEFAULT)
    {
#ifdef _MSC_VER
        // various methods were tested in testReadFile.cpp
        // it appears that C is better for Windows
        method = FILE_READ_METHOD_C;
#else
        method = FILE_READ_METHOD_POSIX;
#endif
    }

    if (method == FILE_READ_METHOD_POSIX)
    {
#ifdef _MSC_VER
        SPI_UTIL_THROW_RUNTIME_ERROR("FILE_READ_METHOD_POSIX is not supported on this platform");
#else
        return FileReadContentsPOSIX(filename, lastUpdateTime);
#endif
    }

    // other methods need a separate look-up for the last update time
    // on Windows this is cheap since the SMB client caches it
    if (lastUpdateTime)
        *lastUpdateTime = FileLastUpdateTime(filename);

    switch(method)
    {
    case FILE_READ_METHOD_C:
        return FileReadContentsC(filename);
    case FILE_READ_METHOD_CPP:
        return FileReadContentsCPP(filename);
    case FILE_READ_METHOD_ITERATOR:
        return FileReadContentsIterator(filename);
    case FILE_READ_METHOD_RDBUF:
        return FileReadContentsRdbuf(filename);
    default:
        SPI_UTIL_THROW_RUNTIME_ERROR("Unknown method " << (int)method);
    }
}

std::string MakeDirectory(const std::string & dirName)
{
    if (dirName.empty())
        SPI_UTIL_THROW_RUNTIME_ERROR("Undefined directory name");

    std::string dn = path::convert(dirName);
    if (path::isdir(dn))
        return std::string(); // nothing created

    if (path::isfile(dn))
        SPI_UTIL_THROW_RUNTIME_ERROR("'" << dn << "' is a file");

#ifdef _MSC_VER
    (void)_mkdir(dn.c_str());
#else
    (void)mkdir(dn.c_str(), 0770);
#endif

    if (!path::isdir(dn))
        SPI_UTIL_THROW_RUNTIME_ERROR("Cannot create directory '" << dn << "'");

    return dn;
}

std::vector<std::string> MakeDirectories(const std::string & dn)
{
    if (dn.empty())
        SPI_UTIL_THROW_RUNTIME_ERROR("Undefined directory name");

    std::string dirName = path::convert(dn);
    std::vector<std::string> makeLater;
    while (!dirName.empty() && !path::isdir(dirName))
    {
        makeLater.push_back(dirName);
        std::string parent = path::dirname(dirName);
        if (parent == dirName)
            break;
        dirName = parent;
    }

    std::vector<std::string> dnsCreated;
    size_t N = makeLater.size();
    for (size_t i = N; i > 0; --i)
    {
        std::string dnToMake = makeLater[i - 1];
        std::string dnCreated = MakeDirectory(dnToMake);
        if (!dnCreated.empty())
            dnsCreated.push_back(dnCreated);
    }

    return dnsCreated;
}

// removes an empty directory
// returns the normalised name if it was removed, or an empty string if there was nothing to remove
// (the name does not exist or is not a directory)
// reports an error if the directory cannot be removed, for example because it is not empty
std::string RemoveEmptyDirectory(const std::string& dn)
{
    if (dn.empty())
        SPI_UTIL_THROW_RUNTIME_ERROR("Undefined directory name");

    std::string dirName = path::convert(dn);

    if (path::isfile(dirName))
        SPI_UTIL_THROW_RUNTIME_ERROR("'" << dirName << "' is a file not a directory");

    if (!path::isdir(dirName))
        return std::string();

#ifdef _MSC_VER
    int rc = _rmdir(dirName.c_str());
#else
    int rc = rmdir(dirName.c_str());
#endif
    int err = rc != 0 ? errno : 0;

    if (rc != 0)
    {
        if (!path::isdir(dirName))
            return std::string(); // someone else removed it first

        SPI_UTIL_THROW_RUNTIME_ERROR("Could not remove directory '" << dirName << "': "
            << std::generic_category().message(err));
    }

    return dirName;
}

DirectoryWalker::DirectoryWalker(
    const std::string& dirName,
    const std::set<std::string>& excludeDirNames,
    bool depthFirst)
    :
    m_current(),
    m_dirName(dirName),
    m_excludeDirNames(excludeDirNames),
    m_unvisited(),
    m_depthFirst(depthFirst),
    m_started(false)
{}

Directory* DirectoryWalker::Next()
{
    if (!m_started)
    {
        m_current = Directory(m_dirName);
        m_started = true;
    }
    else
    {
        if (m_depthFirst)
        {
            // we want to search in alphabetical order but depth first
            // hence we need to push the directories from m_current
            // in reverse order to the front of the unvisited deque
            std::set<std::string>::const_reverse_iterator iter;
            for (iter = m_current.dns.rbegin();
                 iter != m_current.dns.rend();
                 ++iter)
            {
                if (m_excludeDirNames.count(*iter) > 0)
                    continue;
                std::string fdn = path::join(
                    m_current.dn.c_str(), iter->c_str(), 0);
                m_unvisited.push_front(fdn);
            }
        }
        else
        {
            // we are pushing to the back of the unvisited deque
            std::set<std::string>::const_iterator iter;
            for (iter = m_current.dns.begin();
                 iter != m_current.dns.end();
                 ++iter)
            {
                if (m_excludeDirNames.count(*iter) > 0)
                    continue;
                std::string fdn = path::join(
                    m_current.dn.c_str(), iter->c_str(), 0);
                m_unvisited.push_back(fdn);
            }
        }

        if (m_unvisited.size() == 0)
            return 0;

        std::string dn = m_unvisited.front();
        m_unvisited.pop_front();
        m_current = Directory(dn);
    }
    return &m_current;
}

Directory::Directory()
    :
    dn(),
    fns(),
    dns()
{}

Directory::Directory(const std::string& dn)
    :
    dn(dn),
    fns(),
    dns()
{
#ifdef _MSC_VER

    // this code was taken from MSDN help and modified slightly
    // for this context
    WIN32_FIND_DATA ffd;
    TCHAR szDir[MAX_PATH];
    size_t length_of_arg;
    HANDLE hFind = INVALID_HANDLE_VALUE;
    DWORD dwError=0;

    // Check that the input path plus 3 is not longer than MAX_PATH.
    // Three characters are for the "\*" plus NULL appended below.

    StringCchLength(dn.c_str(), MAX_PATH, &length_of_arg);

    if (length_of_arg > (MAX_PATH - 3))
        throw RuntimeError("Directory path is too long.");

    // Prepare string for use with FindFile functions.  First, copy the
    // string to a buffer, then append '\*' to the directory name.

    StringCchCopy(szDir, MAX_PATH, dn.c_str());
    StringCchCat(szDir, MAX_PATH, TEXT("\\*"));

    // Find the first file in the directory.

    hFind = FindFirstFile(szDir, &ffd);
    if (hFind == INVALID_HANDLE_VALUE)
        throw RuntimeError("%s is not a directory", dn.c_str());

    do
    {
        std::string fn(ffd.cFileName);
        if (fn == "." || fn == "..")
            continue;

        if (ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        {
            dns.insert(fn);
        }
        else
        {
            fns.insert(fn);
        }
    }
    while (FindNextFile(hFind, &ffd) != 0);

    dwError = GetLastError();
    FindClose(hFind);
    if (dwError != ERROR_NO_MORE_FILES)
        throw RuntimeError("FindFirstFile failed for %s", dn.c_str());

#else
    DIR* dir = opendir(dn.c_str());
    if (!dir)
        throw RuntimeError("%s is not a directory", dn.c_str());

    spi_boost::shared_ptr<DIR> dir_sp(dir, closedir);

    struct dirent* entry = readdir(dir);
    while (entry)
    {
        std::string fn = &entry->d_name[0];

        if (fn == "." || fn == "..")
        {
            entry = readdir(dir);
            continue;
        }

        std::string ffn = path::join(dn.c_str(), fn.c_str(), 0);
        if (path::isdir(ffn))
        {
            dns.insert(fn);
        }
        else
        {
            fns.insert(fn);
        }
        entry = readdir(dir);
    }
#endif
}

namespace glob
{
    BEGIN_ANONYMOUS_NAMESPACE

    bool HasMagic(const std::string& s)
    {
        return s.find_first_of("*?[") != std::string::npos;
    }

    std::string Join(const std::string& dir,
        const std::string& name)
    {
        if (dir.empty()) return name;
        if (dir[dir.size() - 1] == '/')
            return dir + name;
        return dir + "/" + name;
    }

    // Python rule: wildcards never match a leading '.' unless the pattern
    // component itself starts with '.'.
    bool MatchName(const std::string& pat,
        const std::string& name)
    {
        if (!name.empty() && name[0] == '.' && (pat.empty() || pat[0] != '.'))
            return false;
#ifdef _WIN32
        std::string p = StringLower(pat);
        std::string n = StringLower(name);
        return Match(p, n);
#else
        return Match(pat, name);
#endif
    }

    // Lists one directory without recursing.
    // False if it can't be read.
    bool ListDir(
        const std::string& dir,
        std::vector<std::string>* files,
        std::vector<std::string>* dirs)
    {
        SPI_UTIL_PRE_CONDITION(files);
        SPI_UTIL_PRE_CONDITION(dirs);

        DirectoryWalker walker(
            dir.empty() ? std::string(".") : dir);

        Directory* d = walker.Next();
        if (!d)
            return false;

        files->assign(d->fns.begin(), d->fns.end());
        dirs->assign(d->dns.begin(), d->dns.end());

        return true; // we never call Next() again: no descent
    }

    void ExpandFrom(
        const std::string& base,
        const std::vector<std::string>& comps,
        size_t i,
        bool recursive,
        bool dirsOnly,
        std::vector<std::string>& results)
    {
        std::vector<std::string> files, dirs;
        if (!ListDir(base, &files, &dirs))
            return;

        const std::string& c = comps[i];
        const bool last = (i + 1 == comps.size());

        if (recursive && c == "**")
        {
            if (!last)  // '**' matching zero directories
                ExpandFrom(base, comps, i + 1, recursive, dirsOnly, results);

            for (size_t k = 0; k < dirs.size(); ++k)
            {
                if (dirs[k][0] == '.')
                    continue; // hidden dirs are skipped

                std::string sub = Join(base, dirs[k]);
                if (last)
                    results.push_back(dirsOnly ? sub + "/" : sub);
                ExpandFrom(sub, comps, i, recursive, dirsOnly, results);  // '**' continues
            }
            if (last && !dirsOnly)
            {
                for (size_t k = 0; k < files.size(); ++k)
                {
                    if (files[k][0] != '.')
                        results.push_back(Join(base, files[k]));
                }
            }
            return;
        }

        for (size_t k = 0; k < dirs.size(); ++k)
        {
            if (!MatchName(c, dirs[k]))
                continue;
            std::string sub = Join(base, dirs[k]);
            if (last)
            {
                results.push_back(dirsOnly ? sub + "/" : sub);
            }
            else
            {
                ExpandFrom(sub, comps, i + 1, recursive, dirsOnly, results);
            }
        }
        if (last && !dirsOnly)
        {
            for (size_t k = 0; k < files.size(); ++k)
            {
                if (MatchName(c, files[k]))
                    results.push_back(Join(base, files[k]));
            }
        }
    }

    // matches one pattern element at p against c, and advances p past the element
    bool MatchElement(const char*& p, char c)
    {
        if (*p == '?') { ++p; return true; }
        if (*p == '[')
        {
            const char* q = p + 1;
            bool negate = (*q == '!');
            if (negate) ++q;
            bool found = false, first = true;
            while (*q && (*q != ']' || first))
            {
                first = false;
                if (q[1] == '-' && q[2] && q[2] != ']')
                {
                    if (c >= q[0] && c <= q[2]) found = true;
                    q += 3;
                }
                else
                {
                    if (c == q[0]) found = true;
                    ++q;
                }
            }
            if (*q == ']') { p = q + 1; return found != negate; }
            // no closing bracket: fall through and treat '[' literally
        }
        bool ok = (*p == c);
        ++p;
        return ok;
    }

    END_ANONYMOUS_NAMESPACE

    bool Match(const std::string& pattern, const std::string& fn)
    {
        const char* star = nullptr;   // pattern position just after the last '*'
        const char* mark = nullptr;   // where in s to resume if we backtrack

        const char* s = fn.c_str();
        const char* p = pattern.c_str();

        while (*s)
        {
            if (*p == '*')
            {
                star = ++p;
                mark = s;
                continue;
            }
            const char* q = p;
            if (*p && MatchElement(q, *s))
            {
                p = q;
                ++s;
            }
            else if (star)
            {
                p = star;
                s = ++mark;
            }
            else
                return false;
        }
        while (*p == '*')
            ++p;
        return *p == 0;
    }



    // Expands a pattern against the file system. Results are sorted, use '/'.
    std::vector<std::string> Expand(
        const std::string& pattern,
        bool recursive)
    {
        std::string p = path::posix(pattern);
        const bool dirsOnly = !p.empty() && p[p.size() - 1] == '/';

        std::string base;
        size_t pos = 0;
        if (!p.empty() && p[0] == '/')
        {
            base = "/"; pos = 1;
        }
#ifdef _WIN32
        else if (p.size() >= 2 && p[1] == ':')       // "C:/..." (drive-relative "C:x" not supported)
        {
            base = p.substr(0, 2) + "/";
            pos = (p.size() > 2 && p[2] == '/') ? 3 : 2;
        }
#endif

        std::vector<std::string> comps;
        while (pos <= p.size())
        {
            size_t next = p.find('/', pos);
            if (next == std::string::npos) next = p.size();
            std::string c = p.substr(pos, next - pos);
            if (!c.empty()) comps.push_back(c);      // collapses '//' and a trailing '/'
            pos = next + 1;
        }

        std::vector<std::string> results;
        if (comps.empty()) return results;

        // leading components without wildcards just extend the starting directory
        size_t i = 0;
        while (i + 1 < comps.size() && !HasMagic(comps[i]))
            base = Join(base, comps[i++]);

        ExpandFrom(base, comps, i, recursive, dirsOnly, results);

        std::sort(results.begin(), results.end());
        results.erase(std::unique(results.begin(), results.end()), results.end());
        return results;
    }

} // end of namespace glob

SPI_UTIL_END_NAMESPACE
