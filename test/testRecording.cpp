#include <spi/Map.hpp>
#include <spi/Date.hpp>
#include <spi/Recording.hpp>
#include <spi_util/FileUtil.hpp>

#include <string>
#include <sstream>
#include <vector>
#include <stdio.h>
#include <stdlib.h>

#include <chrono>
#include <thread>

#include <spi_util/TestRunner.hpp>

#ifndef _WIN32
#include <unistd.h>
#include <sys/wait.h>
#endif

static const char* test_version()
{
    return "1.2.3.4";
}

static std::string get_dnLocal()
{
    std::string cwd = spi_util::path::abspath(spi_util::path::getcwd());
    std::string root = cwd;
    std::string dn1;

    // the cwd happens to be different for Windows and other OS'es
    // this is a consequence of the build system
    for (size_t i = 0; i < 5; ++i)
    {
        dn1 = spi_util::path::join(root.c_str(), "test-results", 0);
        if (spi_util::path::isdir(dn1))
            break;
        root = spi_util::path::dirname(root);
    }

    std::string dnLocal = spi_util::path::isdir(dn1) ? dn1 : cwd;

    std::cout << "cwd:" << cwd << std::endl;
    std::cout << "dn1:" << dn1 << std::endl;
    std::cout << "dnLocal:" << dnLocal << std::endl;

    return dnLocal;
}

static void stopRecording()
{
    std::cout << "isRecording before StopRecording: " << spi::IsRecording() << std::endl;
    spi::StopRecording(test_version());
}

static void runScenario(
    const std::string& name,
    const std::vector<double>& intervalMinutes,
    bool use_udp,
    bool use_csv,
    int sleep_ms_start,
    int sleep_ms_intermediate,
    int sleep_ms_final,
    bool flush_start,
    bool stop_recording,
    bool stop_recording_atexit)
{
    std::string serverName = use_udp ? "localhost" : "";

    // 5555 matches what we use in ci/run.py
    int serverPort = use_udp ? 5555 : 0;
    std::string dnLocal = use_csv ? get_dnLocal() : "";

    std::cout << "isRecording before StartRecording: " << spi::IsRecording() << std::endl;
    spi::StartRecording(serverName, serverPort, dnLocal, intervalMinutes, test_version());
    std::cout << "isRecording after StartRecording: " << spi::IsRecording() << std::endl;

    if (stop_recording_atexit)
        atexit(stopRecording);

    if (flush_start)
    {
        std::cout << "FlushRecords: " << spi::FlushRecords() << std::endl;
    }

    if (sleep_ms_start > 0)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(sleep_ms_start));
    }

    spi::AddRecord(name);

    spi::AddRecord("FunctionA");
    spi::AddRecord("FunctionB");
    spi::AddRecord("FunctionB");
    spi::AddRecord("FunctionB");

    if (sleep_ms_intermediate > 0)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(sleep_ms_intermediate));
    }

    spi::AddRecord("CLASS:ClassA");
    spi::AddRecord("CLASS:ClassB");
    spi::AddRecord("FunctionC");
    spi::AddRecord("FunctionC");

    if (sleep_ms_final > 0)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(sleep_ms_final));
    }

    if (stop_recording)
    {
        stopRecording();
    }
}

static void testRecording(void)
{
    runScenario( "Recording", { 0 }, true, true, 0, 0, 0, false, true, false);
}

static void testIntermediateRecording(void)
{
    // 0.02 minutes = 1.2 seconds
    // we want the intermediate sleep to be longer than that and both the intermediate and final sleep to be longer than 1s
    runScenario( "IntermediateRecording", { 0.02, 0.0 }, true, true, 0, 1500, 1500, false, true, false);
}

static void testNoRecording(void)
{
    runScenario( "NoRecording", { 0 }, false, false, 0, 0, 0, true, false, false);
}

#ifndef _WIN32
void testFork()
{
    spi::StartRecording("localhost", 5555, get_dnLocal(), { 0 }, test_version());
    spi::AddRecord("ParentA");
    pid_t pid = fork();
    if (pid == 0)
    {
        spi::AddRecord("ChildB");
        spi::StopRecording("1.2.3.4");
        _exit(0);  // not exit(): do not run the parent's atexit handlers twice
    }
    spi::AddRecord("ParentC");
    waitpid(pid, nullptr, 0);
    spi::StopRecording(test_version());
}
#endif

int main(int argc, char* argv[])
{
    return spi_util::TestRunner(argc, argv,
                      "Recording", testRecording,
                      "IntermediateRecording", testIntermediateRecording,
                      "NoRecording", testNoRecording,
#ifndef _WIN32
                      "Fork", testFork,
#endif
                      nullptr);
}
