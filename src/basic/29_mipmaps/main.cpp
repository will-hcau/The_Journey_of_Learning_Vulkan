#include <cstdlib>
#include <filesystem>
#include <stdexcept>

#include "application.hpp"
#include "applicationConfig.hpp"
#include "logger.hpp"

int main(int argc, char** argv)
{
    Engine::setLogLevel(applicationConfig::kLogLevel);

    try
    {
        if (argc < 1)
            throw std::runtime_error("executable path is unavailable");

        Application application(std::filesystem::absolute(argv[0]).parent_path());

        application.run();
    }
    catch (const std::exception& exception)
    {
        Logger::log(LogLevel::Error, exception.what());
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
