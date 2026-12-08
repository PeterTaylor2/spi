/*

    Sartorial Programming Interface (SPI) runtime libraries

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

#include "../Recording.hpp"
#include "../CommonRuntime.hpp"
#include "../Date.hpp"
#include "../Map.hpp"
#include "../DateTime.hpp"

#include <spi_util/MutexLock.hpp>

#include <unordered_map>
#include <memory>
#include <chrono>
#include <condition_variable>
#include <ratio>
#include <stdexcept>
#include <thread>

#undef DEBUG_LOGGING

#include <iostream>
#include <fstream>
#include <sstream>

// for process id
#ifdef _MSC_VER
#include <process.h>        // _getpid
#else
#include <unistd.h>
#include <sys/types.h>
#include <limits.h>
#include <pthread.h>
#endif

#include <spi_util/Utils.hpp>
#include <spi_util/StringUtil.hpp>
#include <spi_util/UserInfo.hpp>
#include <spi_util/CSV.hpp>
#include <spi_util/JSON.hpp>
#include <spi_util/FileUtil.hpp>
#include <spi_util/UdpUpload.hpp>

SPI_BEGIN_NAMESPACE

namespace
{
    bool g_recording = false;
    std::string g_serverName;
    int g_serverPort = 0;
    std::string g_dnLocal;

    using Clock = std::chrono::steady_clock;
    const Clock::time_point NEVER = Clock::time_point::max();

    // how long StopRecording waits for writes which are still running
    const std::chrono::milliseconds STOP_WAIT(2000);

    // after a failed look-up of the server address we do not try again for this long
    const Clock::duration LOOKUP_RETRY = std::chrono::seconds(60);

    std::vector<double> g_intervalMinutes;   // validated schedule
    size_t g_scheduleIndex = 0;              // next gap to use
    Clock::time_point g_scheduled = NEVER;   // next point on the original grid

    std::unordered_map<std::string, size_t> g_records;

    size_t g_pid = 0;                   // process that called StartRecording
    std::string g_version;              // so a forked child can send its own START

    bool g_forkedChild = false;         // set in the child by pthread_atfork, straight after fork()

#ifndef _MSC_VER
    void OnForkChild()
    {
        g_forkedChild = true;
    }
#endif

    size_t CurrentProcessId()
    {
        try
        {
#ifdef _MSC_VER
            return spi_util::IntegerCast<size_t>(::_getpid());
#else
            return spi_util::IntegerCast<size_t>(::getpid());
#endif
        }
        catch (...) {}
        return 0;
    }

    void ValidateSchedule(const std::vector<double>& minutes)
    {
        if (minutes.empty())
            throw std::invalid_argument("StartRecording: interval schedule must not be empty");

        for (size_t i = 0; i < minutes.size(); ++i)
        {
            double m = minutes[i];
            bool last = (i + 1 == minutes.size());

            if (!(m >= 0.0))   // also catches NaN
                throw std::invalid_argument("StartRecording: intervals must not be negative");
            if (m == 0.0 && !last)
                throw std::invalid_argument("StartRecording: a zero interval is only allowed as the last element");
            if (m > 0.0 && std::chrono::duration_cast<Clock::duration>(
                std::chrono::duration<double, std::ratio<60>>(m)).count() <= 0)
                throw std::invalid_argument("StartRecording: interval is too small");
        }
    }

    // Gap that follows the n-th report (0-based).
    // The last element repeats forever, unless it is the terminating zero.
    // Returns false when there are no more interim reports.
    bool NextGap(size_t n, Clock::duration& gap)
    {
        const size_t last = g_intervalMinutes.size() - 1;
        double m = g_intervalMinutes[n < last ? n : last];
        if (m == 0.0)
            return false;
        gap = std::chrono::duration_cast<Clock::duration>(
            std::chrono::duration<double, std::ratio<60>>(m));
        return true;
    }

    // Move along the original grid (not from 'now') until the next grid point is in the future.
    void AdvanceSchedule(Clock::time_point now)
    {
        while (g_scheduled != NEVER && g_scheduled <= now)
        {
            Clock::duration gap;
            if (NextGap(g_scheduleIndex++, gap))
                g_scheduled += gap;
            else
                g_scheduled = NEVER;
        }
    }

    // e.g. RecordName("RECORDING:START", "1.2.3") gives "RECORDING:START:1.2.3"
    std::string RecordName(const char* base, const char* version)
    {
        std::string name = base;
        if (version && *version)
        {
            name += ":";
            name += version;
        }
        return name;
    }

    struct RecordHeader
    {
        std::string serverIP;           // filled in by the writer thread once the address is known
        std::string serverName;
        int serverPort;
        std::string dnLocal;
        std::string context;
        std::string userName;
        std::string computerName;
        std::string osName;
        size_t processId;

        RecordHeader()
            :
            serverIP(),
            serverName(g_serverName),
            serverPort(g_serverPort),
            dnLocal(g_dnLocal),
            context(),
            userName(),
            computerName(),
            osName(),
            processId(0)
        {
            try
            {
                context = spi_util::StringJoin("|", CommonRuntime::GetContextNames());
            }
            catch (...) {}

            try
            {
                userName = spi_util::UserName();
            }
            catch (...) {}

            try
            {
                computerName = spi_util::ComputerName();
            }
            catch (...) {}

#if defined(_WIN32)
            osName = "windows";
#elif defined(__APPLE__)
            osName = "macos";
#elif defined(__linux__)
            osName = "linux";
#else
            osName = "unknown";
#endif

            processId = CurrentProcessId();
        }
    };

    void WriteRecords(
        const RecordHeader& header,
        const std::unordered_map<std::string, size_t>& records)
    {
        // note we need to be careful not to throw any exceptions since it is likely called from an atexit handler
        // this is for individual data requests - we put an overarching try...catch around the whole function to avoid any exceptions escaping from this function

        // we don't use any global variables in this function
        // they have been copied into RecordHeader header structure

        try
        {
            if (header.serverName.empty() && header.dnLocal.empty())
                return;

            if (records.empty())
                return;

#ifdef DEBUG_LOGGING
            std::cout << "Writing " << records.size() << " records to "
                << header.serverName << "(" << header.serverIP << ")" << ":" << header.serverPort << std::endl;
#endif

            // each row starts with userName, computerName, osName, context
            // then we add the name and the count for that record

            // the five items which are the same in every row are set once
            // Insert replaces the value of an existing key without changing its
            // position, so the key order is the same as before
            spi_util::JSONMapSP jm(new spi_util::JSONMap());

            jm->Insert("user", header.userName);
            jm->Insert("computer", header.computerName);
            jm->Insert("os", header.osName);
            jm->Insert("pid", (double)header.processId);
            jm->Insert("context", header.context);

            std::unique_ptr<spi_util::UDPSender> sender;
            if (!header.serverIP.empty())
            {
                try
                {
                    sender.reset(new spi_util::UDPSender(header.serverIP, header.serverPort));
                }
                catch (std::exception& e)
                {
                    std::cerr << "WriteRecords: cannot send to " << header.serverIP << ": " << e.what() << std::endl;
                }
            }

            std::ofstream os;
            if (!header.dnLocal.empty())
            {
                // fn matches the names written by the UDP server
                std::string fn = spi::Date::Today().ToString() + "-" + header.computerName + "-" + header.osName + ".csv";
                std::string ffn = spi_util::path::join(header.dnLocal.c_str(), fn.c_str(), 0);
                bool needHeader = false;
                {
                    std::ifstream in(ffn, std::ios::binary | std::ios::ate);
                    needHeader = !in.is_open() || in.tellg() == std::streampos(0);
                }
                os.open(ffn, std::ios::app);
                if (!os.is_open())
                {
                    std::cerr << "WriteRecords: cannot open " << ffn << std::endl;
                }
                else if (needHeader)
                {
                    spi_util::csv::WriteLine(os,
                        { "timestamp", "user", "pid", "context", "function", "count" });
                    os << std::endl;
                }
            }

            // the value shares the map (it holds a reference, not a copy), so it always
            // reflects the latest Insert calls - this relies on JSONValue not copying the map
            spi_util::JSONValue jsonValue(jm);
            DateTime now = DateTime::Now(); // local time

            for (auto iter = records.begin(); iter != records.end(); ++iter)
            {
                jm->Insert("function", iter->first);
                jm->Insert("count", (double)iter->second);

                if (sender)
                    sender->SendJSON(jsonValue);

                if (os.is_open())
                {
                    spi_util::csv::WriteLine(os,
                        { now.ToString(),
                            header.userName,
                            std::to_string(header.processId),
                            header.context,
                            iter->first,
                            std::to_string(iter->second) });
                    os << '\n';
                }
            }
            if (os.is_open())
                os.flush(); // at the end of each block of records rather than for each line
        }
        catch (std::exception& e)
        {
            std::cerr << "Exception in WriteRecords: " << e.what() << std::endl;
            return;
        }
        catch (...)
        {
            std::cerr << "Unknown exception in WriteRecords" << std::endl;
            return;
        }
    }

    // ------------------------------------------------------------------
    // JobScheduler threads
    //
    // Every block of records (including START) is written by its own thread.
    // Each block is given a ticket number when it is handed over, and a thread
    // waits until it is its turn before it does anything. That guarantees:
    //   - the blocks are written in the order in which they were handed over
    //   - only one thread at a time looks up or uses the server address
    //   - StopRecording can wait until everything handed over so far has finished
    //
    // The look-up of the server address is done by the thread whose turn it is
    // the first time one is needed (and again at most once per LOOKUP_RETRY if it
    // fails), so the calling thread never waits for DNS, except in StopRecording
    // where the wait is limited to STOP_WAIT.
    //
    // The JobScheduler object is allocated once per StartRecording and is never deleted.
    // A thread which is still running when the process exits can then never touch
    // a destroyed mutex.
    // ------------------------------------------------------------------
    struct JobScheduler
    {
        std::mutex m;
        std::condition_variable cv;
        size_t issued;                  // tickets handed out - only the calling thread touches this
        size_t completed;               // tickets completed - guarded by m

        // the following are only touched by the thread whose turn it is
        bool resolved;
        bool hasFailed;
        Clock::time_point lastFailure;
        std::string ip;

        JobScheduler()
            :
            m(),
            cv(),
            issued(0),
            completed(0),
            resolved(false),
            hasFailed(false),
            lastFailure(),
            ip()
        {
        }
    };

    JobScheduler* g_jobScheduler = nullptr;

    struct Job
    {
        JobScheduler* jobScheduler;
        size_t ticket;
        RecordHeader header;
        std::unordered_map<std::string, size_t> records;

        // takes the contents of r (leaving it empty)
        Job(JobScheduler* js, size_t t, const RecordHeader& h, std::unordered_map<std::string, size_t>& r)
            :
            jobScheduler(js),
            ticket(t),
            header(h),
            records()
        {
            records.swap(r);
        }
    };

    // takes ownership of job
    void RunJob(Job* job)
    {
        std::unique_ptr<Job> owner(job);
        JobScheduler* js = job->jobScheduler;

        try
        {
            {
                std::unique_lock<std::mutex> lock(js->m);
                while (js->completed != job->ticket)
                    js->cv.wait(lock);
            }

            // it is now our turn - no other Job is running

            if (!js->resolved && !job->header.serverName.empty())
            {
                if (!js->hasFailed || Clock::now() - js->lastFailure >= LOOKUP_RETRY)
                {
                    // returns a numeric address unchanged, and an empty string if the look-up fails

#undef EMULATE_SLOW_DNS
#ifdef EMULATE_SLOW_DNS
                    std::this_thread::sleep_for(std::chrono::milliseconds(2500));
#endif

                    std::string ip = spi_util::UDPGetHostByName(job->header.serverName);
                    if (ip.empty())
                    {
                        js->hasFailed = true;
                        js->lastFailure = Clock::now();
                    }
                    else
                    {
                        js->ip = ip;
                        js->resolved = true;
                    }
                }
            }

            // an empty address means WriteRecords skips the UDP upload (the local file is still written)
            job->header.serverIP = js->ip;
            WriteRecords(job->header, job->records);
        }
        catch (...) {}

        {
            std::lock_guard<std::mutex> lock(js->m);
            ++js->completed;
        }
        js->cv.notify_all();
    }

    // hands a block of records to a Job thread (taking the contents of records)
    void StartWrite(const RecordHeader& header, std::unordered_map<std::string, size_t>& records)
    {
        JobScheduler* js = g_jobScheduler;
        size_t ticket = js->issued;
        Job* job = new Job(js, ticket, header, records);
        ++js->issued; // only once the job exists, otherwise later writes would wait for a ticket which never completes

        try
        {
            std::thread t(RunJob, job);
            t.detach();
        }
        catch (...)
        {
            // could not start a thread - write it here (it still waits for its turn)
            RunJob(job);
        }
    }

    // true if everything handed over so far has been written
    bool WaitForWrites(JobScheduler* js, std::chrono::milliseconds limit)
    {
        const Clock::time_point deadline = Clock::now() + limit;

        std::unique_lock<std::mutex> lock(js->m);
        while (js->completed != js->issued)
        {
            if (js->cv.wait_until(lock, deadline) == std::cv_status::timeout)
                return js->completed == js->issued;   // check once more: it may have finished just as we timed out
        }
        return true;
    }

    // We are in a child created by fork(): only the forking thread exists here. The parent's
    // jobScheduler threads do not, so the old JobScheduler may hold a locked mutex and jobs which will never
    // complete. We never touch it again (it is leaked) and start afresh.
    void ReinitialiseAfterFork()
    {
        g_forkedChild = false;
        g_jobScheduler = new JobScheduler(); // fresh, so the address is looked up again (no copy of ip)
        g_records.clear(); // counts copied from the parent are the parent's to send
        g_pid = CurrentProcessId();

        Clock::time_point start = Clock::now();
        g_scheduleIndex = 0;
        g_scheduled = start;
        AdvanceSchedule(start);

        RecordHeader header; // new pid
        std::unordered_map<std::string, size_t> startRecord;
        startRecord.insert({ RecordName("RECORDING:START", g_version.c_str()), 1 });
        StartWrite(header, startRecord);
    }

    // call before anything which uses g_jobScheduler
    void CheckForFork()
    {
#ifndef _MSC_VER // Windows has no fork
        if (g_recording && CurrentProcessId() != g_pid)
        {
            // normally pthread_atfork has set g_forkedChild and we do not get here
            // if we do get here then the records we are about to clear are a mixture
            // if the parent's and child's which we cannot separate - so report this state
            bool undetected = !g_forkedChild;
            ReinitialiseAfterFork();
            if (undetected)
                g_records.insert({ RecordName("RECORDING:FORK_UNDETECTED", g_version.c_str()), 1 });
        }
#endif
    }

} // end of anonymous namespace

void StartRecording(
    const std::string& serverName,
    int serverPort,
    const std::string& dnLocal,
    const std::vector<double>& intervalMinutes,
    const char* version)
{
    ValidateSchedule(intervalMinutes); // before touching any state

    if (g_recording)
        std::cerr << "StartRecording: called while already recording - earlier run abandoned\n";

    g_jobScheduler = nullptr;

    bool has_udp = !serverName.empty() && serverPort > 0;

    if (!serverName.empty() && serverPort <= 0)
    {
        std::cerr << "StartRecording: called with serverName " << serverName << " but with serverPort " << serverPort << " which must be > 0" << std::endl;
        std::cerr << "Ignoring serverName " << serverName << " as a result" << std::endl;
    }

    bool has_csv = !dnLocal.empty();
    const bool enabled = has_udp || has_csv;

    // re-initialise globals
    g_recording = false;
    g_records.clear();
    g_intervalMinutes.clear();
    g_serverName.clear();
    g_serverPort = 0;
    g_dnLocal.clear();
    g_scheduleIndex = 0;
    g_scheduled = NEVER;

    if (!enabled)
        return;

    g_intervalMinutes = intervalMinutes;
    if (has_udp)
    {
        g_serverName = serverName;
        g_serverPort = serverPort;
    }
    if (has_csv)
        g_dnLocal = dnLocal;

    Clock::time_point start = Clock::now();
    g_scheduleIndex = 0;
    g_scheduled = start;
    AdvanceSchedule(start); // first grid point = start + first gap, or NEVER for {0}

    g_pid = CurrentProcessId();
    g_version = (version ? version : "");

    g_forkedChild = false;
#ifndef _MSC_VER
    static bool forkHandlerRegistered = false; // handlers cannot be removed, so register once
    if (!forkHandlerRegistered)
    {
        pthread_atfork(nullptr, nullptr, OnForkChild);
        forkHandlerRegistered = true;
    }
#endif

    g_jobScheduler = new JobScheduler();

    // the header is built here, on the calling thread, so the jobScheduler thread never reads our globals
    RecordHeader header;
    std::unordered_map<std::string, size_t> startRecord;
    startRecord.insert({ RecordName("RECORDING:START", version), 1 });
    StartWrite(header, startRecord);

    // since StartWrite does not depending on g_recording we can set this last
    g_recording = true;
}

void StopRecording(const char* version)
{
    if (!g_recording)
        return;

    CheckForFork();
    JobScheduler* js = g_jobScheduler;
    const std::string stopName = RecordName("RECORDING:STOP", version);

    if (WaitForWrites(js, STOP_WAIT))
    {
        // everything handed over earlier has been written, so we can write the rest here
        // we do not look up the address here - if it is not known there is nothing more we can do
        RecordHeader header;
        header.serverIP = js->ip;
        WriteRecords(header, g_records);
        g_records.clear();

        // thus RECORDING:STOP is always the final message
        g_records.insert({ stopName, 1 });
        WriteRecords(header, g_records);
        g_records.clear();
    }
    else
    {
        // earlier writes are still running (probably a slow look-up of the server address)
        // queue the rest behind them, in order, and hope that the process lives long enough

        AddRecord( RecordName("RECORDING:TIMEOUT", version));

        RecordHeader header;
        if (!g_records.empty())
        {
            std::unordered_map<std::string, size_t> remaining;
            remaining.swap(g_records);
            StartWrite(header, remaining);
        }

        std::unordered_map<std::string, size_t> stopRecord;
        stopRecord.insert({ stopName, 1 });
        StartWrite(header, stopRecord);
    }

    g_recording = false;
}

void AddRecord(const std::string& name)
{
    if (g_recording)
    {
        if (g_forkedChild)
            ReinitialiseAfterFork();

        // if we have passed a scheduled recording time then we
        // record everything we have so far
        //
        // the new record will be included in the next batch
        if (g_scheduled != NEVER)
        {
            Clock::time_point now = Clock::now();
            if (now >= g_scheduled)
            {
                CheckForFork();
                // skip any grid points that we passed while idle
                AdvanceSchedule(now);

                if (!g_records.empty())
                {
                    std::unordered_map<std::string, size_t> records;
                    records.swap(g_records);

                    RecordHeader header;
                    StartWrite(header, records);
                }
            }
        }

        auto iter = g_records.find(name);
        if (iter != g_records.end())
        {
            ++(iter->second);
        }
        else
        {
            g_records.insert({ name,1 });
        }
    }
}

bool IsRecording()
{
    return g_recording;
}

bool FlushRecords()
{
    if (!g_recording)
        return false;

    CheckForFork();  // a child clears the parent's counts here
    JobScheduler* js = g_jobScheduler;

    return WaitForWrites(js, STOP_WAIT);
}

SPI_END_NAMESPACE
