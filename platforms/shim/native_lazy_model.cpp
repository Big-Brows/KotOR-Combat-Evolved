#if defined(K2P_NATIVE_LAZY_MODELS)
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <list>
#include <mutex>
#include <spawn.h>
#include <string>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

namespace {
constexpr size_t CacheLimit = 256 * 1024 * 1024;
constexpr size_t EntryLimit = 64;

struct CachedModel {
    std::string descriptor;
    std::string path;
    size_t bytes;
};
struct ModelCache {
    std::mutex mutex;
    std::list<CachedModel> entries;
    size_t bytes = 0;

    ~ModelCache() {
        for (const auto& entry : entries) unlink(entry.path.c_str());
    }
};
ModelCache cache;

bool Decode(const char* python, const char* helper, const std::string& descriptor, int output) {
    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions) != 0) return false;
    int error = posix_spawn_file_actions_adddup2(&actions, output, STDOUT_FILENO);
    if (!error && output != STDOUT_FILENO)
        error = posix_spawn_file_actions_addclose(&actions, output);
    char* args[] = {const_cast<char*>(python), const_cast<char*>(helper),
                    const_cast<char*>("--decode-model"), const_cast<char*>(descriptor.c_str()), nullptr};
    pid_t child;
    if (!error) error = posix_spawn(&child, python, &actions, nullptr, args, environ);
    posix_spawn_file_actions_destroy(&actions);
    if (error) return false;

    int status;
    pid_t result;
    do { result = waitpid(child, &status, 0); } while (result < 0 && errno == EINTR);
    return result == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

FILE* OpenCacheFile(const std::string& path) {
    const int fd = open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) return nullptr;
    FILE* stream = fdopen(fd, "rb");
    if (!stream) close(fd);
    return stream;
}
}

FILE* K1OpenNativeModel(FILE* input) {
    char descriptorBytes[128];
    const size_t size = fread(descriptorBytes, 1, sizeof descriptorBytes, input);
    if (size < 5 || memcmp(descriptorBytes, "KLMV\n", 5) != 0) {
        rewind(input);
        return input;
    }
    const bool complete = feof(input);
    fclose(input);
    const char* python = getenv("K1_NATIVE_PYTHON");
    const char* helper = getenv("K1_NATIVE_MODEL_HELPER");
    if (!complete || memchr(descriptorBytes, '\0', size) || !python || !helper) return nullptr;

    const std::string descriptor(descriptorBytes, size);
    std::lock_guard<std::mutex> lock(cache.mutex);
    for (auto it = cache.entries.begin(); it != cache.entries.end(); ++it) {
        if (it->descriptor != descriptor) continue;
        if (FILE* cached = OpenCacheFile(it->path)) {
            cache.entries.splice(cache.entries.begin(), cache.entries, it);
            return cached;
        }
        cache.bytes -= it->bytes;
        unlink(it->path.c_str());
        cache.entries.erase(it);
        break;
    }

    const char* temp = getenv("K1_NATIVE_MODEL_CACHE");
    if (!temp || !*temp) return nullptr;
    std::string path = std::string(temp) + "/kotor-ce-model-XXXXXX";
    const int output = mkstemp(&path[0]);
    if (output < 0) return nullptr;
    struct stat metadata {};
    const bool ok = Decode(python, helper, descriptor, output) && fstat(output, &metadata) == 0;
    close(output);
    FILE* decoded = ok ? OpenCacheFile(path) : nullptr;
    if (!decoded || metadata.st_size < 0 || static_cast<unsigned long long>(metadata.st_size) > CacheLimit) {
        unlink(path.c_str());
        if (!decoded) fprintf(stderr, "K1_NATIVE_MODEL_FAIL decode\n");
        return decoded;
    }
    const size_t bytes = static_cast<size_t>(metadata.st_size);
    while (cache.bytes + bytes > CacheLimit || cache.entries.size() >= EntryLimit) {
        auto& oldest = cache.entries.back();
        unlink(oldest.path.c_str());
        cache.bytes -= oldest.bytes;
        cache.entries.pop_back();
    }
    cache.entries.push_front({descriptor, path, bytes});
    cache.bytes += bytes;
    return decoded;
}
#endif
