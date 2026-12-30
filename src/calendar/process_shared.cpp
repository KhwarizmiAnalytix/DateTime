// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "process_shared.h"

#include <string>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__linux__) || defined(__APPLE__)
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <fcntl.h>
#include <sched.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <sys/sysctl.h>
#include <sys/types.h>
#endif
#endif

namespace datetime::detail
{
#if defined(_WIN32)

void** process_shared_slot(const char* key) noexcept
{
    try
    {
        // "Local\": this session; the process id: this process. The mapping lives while a
        // handle to it is open, and the handle below is never closed.
        std::wstring name = L"Local\\";
        for (const char* c = key; *c != '\0'; ++c)
        {
            name += static_cast<wchar_t>(static_cast<unsigned char>(*c));
        }
        name += L"." + std::to_wstring(GetCurrentProcessId());
        HANDLE mapping = CreateFileMappingW(
            INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(void*), name.c_str());
        if (mapping == nullptr)
        {
            return nullptr;
        }
        void* view = MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(void*));
        if (view == nullptr)
        {
            CloseHandle(mapping);
            return nullptr;
        }
        return static_cast<void**>(view);  // zero-filled when created
    }
    catch (...)
    {
        return nullptr;
    }
}

void pin_this_module() noexcept
{
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
        reinterpret_cast<LPCWSTR>(&pin_this_module),
        &self);
}

#elif defined(__linux__) || defined(__APPLE__)

namespace
{
/// What tells this process from an earlier one that had the same id: its start time.
std::string start_time()
{
#if defined(__linux__)
    FILE* stat = std::fopen("/proc/self/stat", "r");
    if (stat == nullptr)
    {
        return {};
    }
    char       buffer[1024] = {};
    const auto size         = std::fread(buffer, 1, sizeof(buffer) - 1, stat);
    std::fclose(stat);
    std::string text(buffer, size);
    // Field 22, starttime; fields from 3 on follow the ')' that closes the command name.
    auto position = text.rfind(')');
    for (int field = 2; position != std::string::npos && field < 22; ++field)
    {
        position = text.find(' ', position + 1);
    }
    if (position == std::string::npos)
    {
        return {};
    }
    return text.substr(position + 1, text.find(' ', position + 1) - position - 1);
#else
    int               mib[] = {CTL_KERN, KERN_PROC, KERN_PROC_PID, static_cast<int>(getpid())};
    struct kinfo_proc info  = {};
    size_t            size  = sizeof(info);
    if (sysctl(mib, 4, &info, &size, nullptr, 0) != 0 || size == 0)
    {
        return {};
    }
    const auto& start = info.kp_proc.p_starttime;
    return std::to_string(start.tv_sec) + std::to_string(start.tv_usec);
#endif
}

char shm_name[64] = {};  // unlinked at exit by the copy that created it

void unlink_shm()
{
    shm_unlink(shm_name);
}
}  // namespace

void** process_shared_slot(const char* key) noexcept
{
    try
    {
        const std::string start = start_time();
        if (start.empty())
        {
            return nullptr;
        }
        // macOS limits the name to 31 characters: keep the key short.
        const std::string name =
            "/" + std::string(key) + "." + std::to_string(getpid()) + "." + start;
#if defined(__APPLE__)
        if (name.size() > 31)
        {
            return nullptr;
        }
#endif
        int  fd      = shm_open(name.c_str(), O_RDWR | O_CREAT | O_EXCL, 0600);
        bool created = fd >= 0;
        if (!created)
        {
            if (errno != EEXIST)
            {
                return nullptr;
            }
            fd = shm_open(name.c_str(), O_RDWR, 0600);
            if (fd < 0)
            {
                return nullptr;
            }
        }
        if (created)
        {
            if (ftruncate(fd, sizeof(void*)) != 0)
            {
                close(fd);
                shm_unlink(name.c_str());
                return nullptr;
            }
            std::strncpy(shm_name, name.c_str(), sizeof(shm_name) - 1);
            std::atexit(unlink_shm);
        }
        else
        {
            // The creator may not have sized it yet: mapping it now would fault on access.
            struct stat info = {};
            for (int tries = 0;
                fstat(fd, &info) == 0 && info.st_size < static_cast<off_t>(sizeof(void*));
                ++tries)
            {
                if (tries == 100000)
                {
                    close(fd);
                    return nullptr;
                }
                sched_yield();
            }
        }
        void* view = mmap(nullptr, sizeof(void*), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        close(fd);
        return view == MAP_FAILED ? nullptr : static_cast<void**>(view);  // zero-filled
    }
    catch (...)
    {
        return nullptr;
    }
}

void pin_this_module() noexcept
{
    // Reopen the module holding this code with RTLD_NODELETE and keep the handle, so that no
    // dlclose unloads it. Where this code is in the executable there is nothing to keep.
    Dl_info info = {};
    if (dladdr(reinterpret_cast<const void*>(&pin_this_module), &info) != 0 &&
        info.dli_fname != nullptr)
    {
        dlopen(info.dli_fname, RTLD_LAZY | RTLD_NOLOAD | RTLD_NODELETE);
    }
}

#else

void** process_shared_slot(const char* /*key*/) noexcept
{
    return nullptr;
}

void pin_this_module() noexcept {}

#endif
}  // namespace datetime::detail
