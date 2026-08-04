#import <Foundation/Foundation.h>

#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <utility>

#include <fcntl.h>
#include <unistd.h>

namespace
{

class MarkerCleanup final
{
public:
    MarkerCleanup(std::string markerPath, std::string temporaryMarkerPath)
        : markerPath_(std::move(markerPath)),
          temporaryMarkerPath_(std::move(temporaryMarkerPath))
    {
    }

    MarkerCleanup(const MarkerCleanup&) = delete;
    MarkerCleanup& operator=(const MarkerCleanup&) = delete;

    ~MarkerCleanup()
    {
        unlink(temporaryMarkerPath_.c_str());
        unlink(markerPath_.c_str());
    }

private:
    std::string markerPath_;
    std::string temporaryMarkerPath_;
};

bool WriteAll(const int descriptor, const char* bytes, const std::size_t length)
{
    std::size_t written = 0;
    while (written < length)
    {
        const ssize_t result = write(descriptor, bytes + written, length - written);
        if (result < 0 && errno == EINTR)
        {
            continue;
        }
        if (result <= 0)
        {
            return false;
        }
        written += static_cast<std::size_t>(result);
    }
    return true;
}

} // namespace

int main(const int argumentCount, char** arguments)
{
    @autoreleasepool
    {
        if (argumentCount != 3 || std::strcmp(arguments[1], "--marker") != 0)
        {
            return 64;
        }

        const std::string markerPath(arguments[2]);
        const std::string temporaryMarkerPath =
            markerPath + "." + std::to_string(getpid()) + ".tmp";
        MarkerCleanup cleanup(markerPath, temporaryMarkerPath);

        const int descriptor =
            open(temporaryMarkerPath.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
        if (descriptor < 0)
        {
            return 1;
        }
        char processId[32] = {};
        const int length =
            std::snprintf(processId, sizeof(processId), "%d\n", getpid());
        if (length <= 0 ||
            !WriteAll(descriptor, processId, static_cast<std::size_t>(length)))
        {
            close(descriptor);
            return 1;
        }
        if (close(descriptor) != 0 ||
            rename(temporaryMarkerPath.c_str(), markerPath.c_str()) != 0)
        {
            return 1;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(1500));
        return 0;
    }
}
