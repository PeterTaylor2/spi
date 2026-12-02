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
#include "ClockUtil.hpp"
#include "StringUtil.hpp"

#include "Utils.hpp"

#include <fstream>
#include <map>
#include <string>
#include <vector>

#include <iostream>
#include <chrono>
#include <thread>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

SPI_UTIL_NAMESPACE

namespace
{
    long long NowNanoseconds()
    {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
    }
}

void Sleep(int ms)
{
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

Clock::Clock()
    :
    m_start(0)
{
}

void Clock::Start()
{
    m_start = NowNanoseconds();
}

double Clock::Time() const
{
    return (double)(NowNanoseconds() - m_start) / 1e9;
}

namespace {

    static ClockEvents g_clockEvents;

    static ClockFunction* g_parent = nullptr;

} // end of anonymous namespace

/*
 * For low-level logging purposes call ClockStart to start keeping track
 * of time.
 *
 * When you have an event that you want to log then call ClockLog.
 *
 * When you are done call ClockWrite which will flush the entries to file.
 */

void ClockEventsStart()
{
    g_clockEvents.Start();
}

/*
 * Call this to write all the events to the given file.
 * If ClockStart has not been called then this function does nothing.
 */
void ClockEventsWrite(const char* filename)
{
    g_clockEvents.Write(filename);
}

ClockEvents::ClockEventCount::ClockEventCount()
    :
    count(0),
    time(0.0),
    totalTime(0.0)
{}

ClockEvents::ClockEvents()
    :
    m_indexEvents(),
    m_clock(),
    m_started(false),
    m_time(),
    m_unallocatedTime()
{}

void ClockEvents::Start()
{
    m_started = true;
    m_indexEvents.clear();
    m_clock.Start();
    m_unallocatedTime = 0.0;
    m_time = m_clock.Time();
}

double ClockEvents::Log(const char* msg, double extraTime, bool recursive)
{
    if (!m_started)
        return 0.0;

    double time = m_clock.Time();
    double elapsedTime = time - m_time + m_unallocatedTime;
    double totalTime = elapsedTime + extraTime;
    m_unallocatedTime = 0.0;
    AddClockEvent(msg, elapsedTime, totalTime, recursive);

    // re-calculate the time to avoid the overhead of adding to the index of clock events
    m_time = m_clock.Time();

    return totalTime;
}

void ClockEvents::Write(const char* filename)
{
    if (!m_started)
        return;

    try
    {
        Profile profile;
        GetProfile(profile);

        char buf[256];

#ifdef _MSC_VER
        sprintf(buf, "C:/temp/%s", filename);
#else
        sprintf(buf, "%s/%s", getenv("HOME"), filename);
#endif

        profile.Write(buf);
    }
    catch (...)
    {
        // ignore exceptions
    }

    Clear();
}

Profile::Profile()
{
    Clear();
}

void Profile::Clear()
{
    names.clear();
    times.clear();
    fractionalTimes.clear();
    numCalls.clear();
    totalTimes.clear();
    fractionalTotalTimes.clear();
    numRecursiveCalls.clear();

    totalTime = 0.0;
    count = 0;
}

void Profile::Write(const char* filename) const
{
    char buf[128];

    std::ofstream ostr(filename);
    if (totalTime > 0.0)
    {
        ostr << std::endl;
        sprintf(buf, "%-50s : %10s : %6s : %10s : %7s (%s)",
            "name", "time", "time%", "totalTime", "total%", "numCalls:recursive");
        ostr << buf << std::endl;
        for (size_t i = 0; i < count; ++i)
        {
            sprintf(buf, "%-50s : %10.6f : %5.2f%% : %10.6f : %6.2f%% (%d:%d)",
                names[i].c_str(), times[i], 100 * fractionalTimes[i],
                totalTimes[i], 100 * fractionalTotalTimes[i], numCalls[i],
                numRecursiveCalls[i]);
            ostr << buf << std::endl;
        }
        sprintf(buf, "%50s   ==========", "");
        ostr << buf << std::endl;
        sprintf(buf, "%-50s : %10.6f", "Total", totalTime);
        ostr << buf << std::endl;
    }
    ostr << std::endl;
    ostr << Timestamp() << std::endl;
    ostr.close();
}

void ClockEvents::GetProfile(Profile& profile) const
{
    profile.Clear();

    std::map<std::string, double> indexTime;
    std::map<std::string, int> indexCount;
    std::map<std::string, int> indexRecursiveCount;
    std::map<std::string, double> indexTotalTime;
    double grandTotalTime = 0.0;
        
    size_t numEvents = m_indexEvents.size();

    for (IndexClockEventCount::const_iterator iter = m_indexEvents.begin();
        iter != m_indexEvents.end(); ++iter)
    {
        indexTime[iter->first] += iter->second.time;
        indexCount[iter->first] += iter->second.count;
        indexRecursiveCount[iter->first] += iter->second.recurseCount;
        indexTotalTime[iter->first] += iter->second.totalTime;
        grandTotalTime += iter->second.time;
    }

    for (std::map<std::string, double>::const_iterator iter = indexTime.begin();
        iter != indexTime.end(); ++iter)
    {
        // We cannot filter out the anonymous-namespace at the
        // ClockFunction level since the string might have been static
        std::string noAnonymous = StringReplace(
            iter->first, "`anonymous-namespace'", "");
        double timeFraction = grandTotalTime > 0.0 ? iter->second / grandTotalTime : 0.0;

        double totalTime = indexTotalTime[iter->first];
        double totalTimeFraction = totalTime > 0.0 ? totalTime / grandTotalTime : 0.0;

        profile.names.push_back(noAnonymous);
        profile.times.push_back(iter->second);
        profile.fractionalTimes.push_back(timeFraction);
        profile.numCalls.push_back(indexCount[iter->first]);
        profile.totalTimes.push_back(totalTime);
        profile.fractionalTotalTimes.push_back(totalTimeFraction);
        profile.numRecursiveCalls.push_back(indexRecursiveCount[iter->first]);
    }
    profile.totalTime = grandTotalTime;
    profile.count = profile.names.size();

    SPI_UTIL_POST_CONDITION(profile.count == profile.times.size());
    SPI_UTIL_POST_CONDITION(profile.count == profile.fractionalTimes.size());
    SPI_UTIL_POST_CONDITION(profile.count == profile.numCalls.size());
    SPI_UTIL_POST_CONDITION(profile.count == profile.totalTimes.size());
    SPI_UTIL_POST_CONDITION(profile.count == profile.fractionalTotalTimes.size());
    SPI_UTIL_POST_CONDITION(profile.count == profile.numRecursiveCalls.size());
}

void ClockEvents::Clear()
{
    m_started = false;
    m_indexEvents.clear();
}

void ClockEvents::AddClockEvent(
    const char* msg,
    double time,
    double totalTime,
    bool recursive)
{
    // the time spent in this function is not counted by the event clock
    std::string name(msg);
    IndexClockEventCount::iterator iter = m_indexEvents.find(name);
    if (iter == m_indexEvents.end())
    {
        ClockEventCount total;
        total.count = 1;
        total.time = time;
        total.totalTime = totalTime;

        total.recurseCount = recursive ? 1 : 0;

        m_indexEvents.insert(IndexClockEventCount::value_type(name, total));
    }
    else
    {
        iter->second.count += 1;
        iter->second.time += time;
        iter->second.totalTime += totalTime;
        iter->second.recurseCount += (recursive ? 1 : 0);
    }
}

ClockFunction::ClockFunction(const char* func, ClockEvents* events)
    :
    m_func(func),
    m_unallocatedTime(),
    m_events(events),
    m_parent(g_parent),
    m_extraTime(),
    m_recursive(false),
    m_active(true)
{
    if (!m_events)
        m_events = &g_clockEvents;

    if (m_events->m_started)
    {
        double time = m_events->m_clock.Time();
        double unallocated = time - m_events->m_time;

        m_unallocatedTime = m_events->m_unallocatedTime + unallocated;
        m_events->m_unallocatedTime = 0.0;

        m_events->m_time = m_events->m_clock.Time();

        g_parent = this;
    }

    set_recursive();
}

ClockFunction::~ClockFunction()
{
    shutdown();
}

void ClockFunction::rename(const char* func)
{
    m_func = func;
    set_recursive();
}

void ClockFunction::shutdown()
{
    if (m_active)
    {
        if (m_events->m_started)
        {
            double elapsedTime = m_events->Log(m_func, m_extraTime, m_recursive);
            m_events->m_unallocatedTime = m_unallocatedTime;
            g_parent = m_parent;
            if (g_parent)
                g_parent->m_extraTime += elapsedTime;
        }
        m_active = false;
    }
}

void ClockFunction::set_recursive()
{
    ClockFunction* parent = m_parent;
    m_recursive = false;
    int count = 0;
    while (parent)
    {
        ++count;
        if (parent->m_func == m_func)
        {
            m_recursive = true;
            break;
        }
        parent = parent->m_parent;
        if (count > 20)
        {
            std::cout << __func__ << "excessive recursion" << std::endl;
            break;
        }
    }
}

SPI_UTIL_END_NAMESPACE
