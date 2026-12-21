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
#ifndef SPI_REPLAY_HPP
#define SPI_REPLAY_HPP

/*
***************************************************************************
* Replay.hpp
***************************************************************************
* Functions and classes for reading a replay log and playing it back.
***************************************************************************
*/

#include "RefCounter.hpp"

#include <string>
#include <vector>

SPI_BEGIN_NAMESPACE

SPI_DECLARE_RC_CLASS(Service);
SPI_DECLARE_RC_CLASS(Map);
SPI_DECLARE_RC_CLASS(ReplayLog);
SPI_DECLARE_RC_CLASS(ReplayAction);
SPI_DECLARE_RC_CLASS(ObjectRefCache);
SPI_DECLARE_RC_CLASS(ReplayFunctionAction);
SPI_DECLARE_RC_CLASS(ReplayObjectAction);

/**
 * Main function which runs the replay.
 *
 * You must start any services necessary for reading the log file before
 * starting the replay.
 */
SPI_IMPORT
void mainReplay(int argc, char* argv[]);

class ReplayCodeGenerator : public RefCounter
{
public:
    virtual ~ReplayCodeGenerator() {}
    virtual void GenerateFunction(const ReplayFunctionActionConstSP& action) = 0;
    virtual void GenerateObject(const ReplayObjectActionConstSP& action) = 0;
};

/**
 * The base class for replay actions.
 *
 * After we read the replay log we convert it to an ordered list of actions.
 * This can be done without reference to the underlying service. However the
 * service is needed to execute each action.
 */
class SPI_IMPORT ReplayAction : public RefCounter
{
public:
    virtual void execute(
        const ServiceSP& svc,
        const ObjectRefCacheSP& cache) const = 0;

    virtual void generateCode(ReplayCodeGenerator* generator) const = 0;
    virtual std::string description() const = 0;
};

class SPI_IMPORT ReplayFunctionAction : public ReplayAction
{
public:
    ReplayFunctionAction(const MapConstSP& inputs, const MapConstSP& output, const std::string& location);
    void execute(
        const ServiceSP& svc,
        const ObjectRefCacheSP& cache) const override;
    void generateCode(ReplayCodeGenerator* generator) const override;
    std::string description() const override;

    const MapConstSP& inputs() const;
    const MapConstSP& output() const;
    const std::string& location() const;
private:
    MapConstSP m_inputs;
    MapConstSP m_output;
    std::string m_location;
};

class SPI_IMPORT ReplayObjectAction : public ReplayAction
{
public:
    ReplayObjectAction(const MapConstSP& inputs);
    void execute(
        const ServiceSP& svc,
        const ObjectRefCacheSP& cache) const override;
    void generateCode(ReplayCodeGenerator* generator) const override;
    std::string description() const override;

    const MapConstSP& inputs() const;
private:
    MapConstSP  m_inputs;
};

/**
 * Defines a replay log - a log of all calls made in a session.
 */
class SPI_IMPORT ReplayLog : public RefCounter
{
public:
    ReplayLog(const std::vector<MapConstSP>& items,
        const std::vector<std::string>& comments, // for each item, the comment preceding it (if any)
        const std::vector<std::string>& serviceNames);
    ~ReplayLog();

    /// <summary>
    /// Executes the replay log. This will essentially repeat all the functions
    /// that were logged in the ReplayLog.
    ///
    /// If you provide the logfilename, then logging will be started in
    /// which case the output in the logfilename should match the output
    /// in the original file if you want to use this for regression testing.
    /// 
    /// However, note that you can set the logging options to change the format
    /// of the contents of the logfilename. This might be of benefit if you
    /// want to compare the results of replaying using two different versions
    /// of the underlying library.
    /// </summary>
    /// <param name="svc">
    /// The service object which knows how to convert maps to objects.
    /// </param>
    /// <param name="logfilename">
    /// The name of a logfile - if this is not empty then a log will be
    /// written to this file.This should be the match the original file
    /// (unless you actively set loggingOptions to anything other than "ACC".
    /// </param>
    /// <param name="verbose">
    /// When set to true, displays progress to stdout.
    /// </param>
    /// <param name="timings">
    /// When set to true, some timing information is displayed to stdout.
    /// </param>
    /// <param name="loggingOptions">
    /// Can be used to enable comparison between replaying the same log
    /// with two different versions of the software by eliminating any
    /// noise due to different object reference numbers etc.
    /// 
    /// Typical value might be "NOREF;LOACC"
    /// </param>

    void execute(const ServiceSP& svc, const std::string& logfilename,
        bool verbose = false,
        bool timings = false,
        const char* loggingOptions = "");

    void generateCode(ReplayCodeGenerator* generator);

    /** reads the replay log from a filename */
    static ReplayLogSP Read(const std::string& infilename, bool verbose = false);

    /** reads the replay log from an input stream and name */
    static ReplayLogSP Read(const char* streamName, std::istream& istr, bool verbose = false);

    /** returns all the maps in the replay log */
    const std::vector<MapConstSP>& items() const;

    const std::vector<std::string>& comments() const;
    const std::vector<std::string>& serviceNames() const;

    /** returns all the actions in the replay log */
    const std::vector<ReplayActionConstSP>& actions();

private:
    ReplayLog();

    void findActions();

    std::vector<MapConstSP>     m_items;
    std::vector<std::string>    m_comments;
    std::vector<std::string>    m_serviceNames;
    std::vector<ReplayActionConstSP> m_actions;

    // prevent copying */
    ReplayLog(const ReplayLog&);
    ReplayLog& operator=(const ReplayLog&);
};

SPI_END_NAMESPACE

#endif
