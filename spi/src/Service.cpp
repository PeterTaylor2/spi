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
#include "Service.hpp"

#include "CommonRuntime.hpp"
#include "ObjectTextStreamer.hpp"
#include "ObjectJSONStreamer.hpp"
#include "Function.hpp"
#include "EnumHelper.hpp"
#include "ValueToObject.hpp"
#include "IObjectMap.hpp"
#include "RuntimeError.hpp"
#include "InputValues.hpp"
#include "StringUtil.hpp"
#include "Session.hpp"
#include "ObjectPut.hpp"

#ifndef SPI_NO_CURL
#include "ObjectURL.hpp"
#endif

#include <spi_util/Utils.hpp>

#undef SPI_UTIL_CLOCK_EVENTS
#include <spi_util/ClockUtil.hpp>
#include <spi_util/FileUtil.hpp>

#include <time.h>

SPI_BEGIN_NAMESPACE

ServiceSP Service::Make(
    const char* name,
    const char* ns,
    const char* version)
{
    return ServiceSP(new Service(name, ns, version));
}

ServiceSP Service::Make(
    const char* name,
    const ServiceSP& svc)
{
    return ServiceSP(new Service(name, svc));
}

ServiceSP Service::CommonService()
{
    // as such this will get deleted in random sequence once created
    // if we want to control the deletion we need a specific shutdown
    // routine and change commonService to be a global static
    static ServiceSP commonService;

    if (!commonService)
    {
        commonService = new Service();
    }

    return commonService;
}

Service::Service(
    const char* name,
    const char* ns,
    const char* version)
    :
    m_commonService(false),
    m_name(name),
    m_namespace(ns),
    m_version(version),
    m_typeRegistry(),
    m_functions(),
    m_enums(),
    m_connections(0),
    m_isLogging(false),
    m_commonRuntime(CommonRuntime::Make())
{
    Init();
}

Service::Service(
    const char* name,
    const ServiceSP& svc)
    :
    m_commonService(false),
    m_name(name),
    m_namespace(svc->m_namespace),
    m_version(svc->m_version),
    m_typeRegistry(),
    m_functions(svc->m_functions),
    m_enums(svc->m_enums),
    m_connections(0),
    m_isLogging(false),
    m_commonRuntime(svc->m_commonRuntime)
{
    SPI_PRE_CONDITION(svc);
    m_typeRegistry.import_types(svc->m_typeRegistry);
    Init();
}

Service::Service()
    :
    m_commonService(true),
    m_name(),
    m_namespace(),
    m_typeRegistry(),
    m_functions(),
    m_enums(),
    m_connections(0),
    m_isLogging(false),
    m_commonRuntime(CommonRuntime::Make())
{
    Init();
}

void Service::Init()
{
    m_commonRuntime->add_service(this);
}

void Service::set_logging(bool logging)
{
    m_isLogging = logging;
}

// this function is called by the start_service function for a specific service
// it is not required to call start_service and stop_service
void Service::start_up()
{
    if (m_connections == 0)
    {
        // do nothing for the moment
    }
    ++m_connections;
}

// this function is called by the stop_service function for a specific service
// it is not required to call start_service and stop_service
void Service::shut_down()
{
    if (m_connections <= 0)
        return;

    --m_connections;

    if (m_connections == 0)
    {
        m_commonRuntime->remove_service(this);
    }
}

bool Service::is_shut_down() const
{
    return m_connections <= 0;
}

Service::~Service()
{
    if (m_connections > 0)
    {
        m_connections = 1; // to force a shut-down
        shut_down();
    }
    else if (m_connections == 0)
    {
        // this means that start_up / shut_down have not been used
        // however we still need to remove the service from the common runtime
        m_commonRuntime->remove_service(this);
    }
}

void Service::add_svo(const char* name)
{
    if (name)
        m_svos.push_back(std::string(name));
}

std::vector<std::string> Service::svos() const
{
    return m_svos;
}

void Service::add_object_type(ObjectType* type)
{
    // we allow the common service types to be overwritten
    // at present only native Python types can be put into the common service
    m_typeRegistry.add_type(type, m_commonService);
    type->set_service(this);
}

ObjectType* Service::get_object_type(const char* className) const
{
    SPI_UTIL_CLOCK_FUNCTION();

    if (m_commonService)
        return m_commonRuntime->get_object_type(className);
    return m_typeRegistry.get_type(className);
}

ObjectType* Service::get_object_type(const std::string& className) const
{
    SPI_UTIL_CLOCK_FUNCTION();

    if (m_commonService)
        return m_commonRuntime->get_object_type(className);
    return m_typeRegistry.get_type(className);
}

void Service::add_function_caller(FunctionCaller* caller)
{
    std::string funcName(caller->name);
    if (m_functions.count(funcName) != 0)
        throw RuntimeError("Duplicate function name %s in service %s",
            caller->name, m_name.c_str());

    m_functions[funcName] = caller;
}

FunctionCaller* Service::get_function_caller(const char* funcName) const
{
    std::map<std::string,FunctionCaller*>::const_iterator iter =
        m_functions.find(std::string(funcName));

    if (iter == m_functions.end())
        throw RuntimeError("Unknown function name %s in service %s",
            funcName, m_name.c_str());

    return iter->second;
}

std::vector<std::string> Service::get_function_names() const
{
    std::vector<std::string> names;
    names.reserve(m_functions.size());

    std::map<std::string,FunctionCaller*>::const_iterator iter;
    for (iter = m_functions.begin(); iter != m_functions.end(); ++iter)
        names.push_back(iter->first);

    return names;
}

void Service::add_enum_info(EnumInfo* info)
{
    const std::string& enumName = info->Name();
    if (m_enums.count(enumName) != 0)
        throw RuntimeError("Duplicate enum name %s in service %s",
            enumName.c_str(), m_name.c_str());

    m_enums[enumName] = info;
}

EnumInfo* Service::get_enum_info(const std::string& enumName) const
{
    std::map<std::string,EnumInfo*>::const_iterator iter =
        m_enums.find(enumName);

    if (iter == m_enums.end())
        throw RuntimeError("Unknown enum name %s in service %s",
            enumName.c_str(), m_name.c_str());

    return iter->second;
}

std::vector<std::string> Service::get_enums() const
{
    std::vector<std::string> enums;
    for (std::map<std::string,EnumInfo*>::const_iterator iter = m_enums.begin();
         iter != m_enums.end(); ++iter)
    {
        enums.push_back(iter->first);
    }
    return enums;
}

ObjectConstSP Service::object_from_map(
    IObjectMap* aMap,
    const ObjectRefCacheSP& cache,
    const MapConstSP& metaData) const
{
    SPI_UTIL_CLOCK_FUNCTION();

    const std::string& className = aMap->ClassName();
    if (className.empty())
        throw RuntimeError("%s: Object map has no name", __FUNCTION__);
    ObjectType* type = get_object_type(className);

    ValueToObject valueToObject(share_this(this), cache);
    return type->make_from_map(aMap, valueToObject, metaData);
}

ObjectConstSP Service::object_from_data(
    const std::string& data, // can be binary or text
    const std::string& streamName,
    bool allowBinary,
    const MapConstSP& metaData,
    bool noThrow) const
{
    // we will try the stream with all the streamers of the matching type
    // (binary or text)
    //
    // the first N characters of the stream must match the recognizer
    // for the registered format
    //
    // hence we fail if we don't recognize the object or when having
    // recognized the object we cannot parse the remainder of the stream

    SPI_UTIL_CLOCK_FUNCTION();

    int size = spi_util::IntegerCast<int>(data.size());

    spi_util::Clock clock;
    clock.Start();

    const std::vector<std::string>& formats = IObjectStreamer::Formats(allowBinary);

    for (auto iter = formats.begin(); iter != formats.end(); ++iter)
    {
        SPI_UTIL_CLOCK_BLOCK("Service::object_from_data: try_format_loop");

        const char* recognizer = IObjectStreamer::Recognizer(*iter);

        SPI_POST_CONDITION(recognizer);

        // read the first N characters from the stream
        // if it matches the recognizer then we are good to go
        size_t rlen = strlen(recognizer);

        if (rlen == 0)
            continue; // we don't allow empty recognizers

        std::string buf = data.substr(0, rlen);

        if (buf == recognizer)
        {
            SPI_UTIL_CLOCK_BLOCK(recognizer); // recognizer is const char* so we can use it as a clock block name

            IObjectStreamerSP streamer = IObjectStreamer::Make(
                share_this(this), *iter);

            size_t offset = streamer->uses_recognizer() ? 0 : rlen;

            ObjectConstSP obj;

            obj = streamer->from_data(streamName, data, offset, metaData);

            {
                // put this code in a separate block so that we can separately measure the time taken to add the meta data
                // we cannot put this outside the loop since the loop is broken by returning the object
                SPI_UTIL_CLOCK_BLOCK("Service::object_from_data: add_meta_data");

                double parseTime = clock.Time();
                ObjectPutMetaData(obj,
                    { "parseTime", "size" },
                    { 1e3 * parseTime, size });

                try
                {
                    DateTime timestamp = obj->get_timestamp(); // from object_id if it exists
                    if (!timestamp)
                        timestamp = DateTime::Now(true); // universal time
                    ObjectPutMetaData(obj, "timestamp", timestamp);
                }
                catch (...)
                {
                    // ignore failures here
                }
            }

            return obj;
        }
    }

    if (noThrow)
        return ObjectConstSP();

    SPI_UTIL_CLOCK_BLOCK("Service::object_from_data: unrecognized_exception");

    SPI_THROW_RUNTIME_ERROR(
        streamName << ": Could not recognize any of the file formats: "
        << spi_util::StringJoin(",", formats));
}

ObjectConstSP Service::object_from_string(
    const std::string& objectString,
    bool parserNoThrow) const
{
    // strings are always in text format so we won't try binary formats
    ObjectConstSP obj = object_from_data(objectString, std::string(), false, {}, parserNoThrow);
    return obj;
}

ObjectConstSP Service::object_from_file(const std::string& filename, bool parserNoThrow) const
{
#ifndef SPI_NO_CURL
    if (spi_util::StringStartsWith(filename, "http://") ||
        spi_util::StringStartsWith(filename, "file://"))
    {
        const int timeout = 10; // measured in seconds
        const int cacheAge = 0;
        return object_from_url(filename, timeout, cacheAge, parserNoThrow);
    }
#endif

#ifdef SPI_UTIL_CLOCK_EVENTS
    std::string logfilename = spi_util::path::basename(filename);
    SPI_UTIL_CLOCK_EVENTS_START();
#endif

    SPI_UTIL_CLOCK_FUNCTION();

    const std::vector<std::string> formats = IObjectStreamer::Formats(true);
    if (formats.size() == 0)
        throw RuntimeError("No registered formats for reading objects");

    // keep track of readStart in case we have a very slow read and want to investigate later
    DateTime readStart = DateTime::Now(true); // universal time

    // readTime covers getting the file time as well as reading the file
    spi_util::Clock clock;
    clock.Start();

    // we read the whole file and close it as soon as possible
    //
    // we read in binary format - a text streamer should have no
    // problem with extra white space
    //
    // we will have written text files in text mode simply so that humans
    // can read the files using notepad on windows (for example)
    double timestamp = 0.0;
    std::string data;
    if (m_commonRuntime->use_read_cache)
    {
        timestamp = spi_util::FileLastUpdateTime(filename);
        ObjectConstSP obj = m_commonRuntime->object_from_read_cache(
            filename, timestamp);
        if (obj)
            return obj;

        data = spi_util::FileReadContents(filename.c_str());
    }
    else
    {
        data = spi_util::FileReadContents(filename.c_str(),
            spi_util::FILE_READ_METHOD_DEFAULT, &timestamp);
    }

    double readTime = clock.Time();
    size_t size = data.size();

    MapSP metaData(new Map(""));
    metaData->SetValue("filename", Value(filename));
    metaData->SetValue("filetime", Value(DateTime(timestamp)));
    metaData->SetValue("readStart", Value(readStart));
    metaData->SetValue("readTime", 1e3 * readTime);

    ObjectConstSP obj = object_from_data(data, filename, true, metaData, parserNoThrow);

    // to save memory, we need to avoid keeping huge objects in the read_cache
    // we cannot measure the amount of memory used by obj
    // our best effort is to look at the size of the serialized object
    if (m_commonRuntime->use_read_cache && size > 0 && size < 65536)
    {
        m_commonRuntime->object_to_read_cache(obj, filename, timestamp);
    }
    // note that is a NO-OP unless spi::session::start_session() has been called
    spi::session::add_file_name(filename);
    SPI_UTIL_CLOCK_SHUTDOWN_FUNCTION(); // else not recorded
    SPI_UTIL_CLOCK_EVENTS_WRITE(logfilename.c_str());
    return obj;
}

ObjectConstSP Service::object_from_url(
    const std::string& url,
    int timeout,
    int cacheAge,
    bool parserNoThrow) const
{
#ifndef SPI_NO_CURL
    try
    {
        spi_util::Clock clock;
        clock.Start();
        // keep track of readStart in case we have a very slow read and want to investigate later
        DateTime readStart = DateTime::Now(true); // universal time
        const std::string& contents = read_url(url, timeout, cacheAge);
        double readTime = clock.Time();
        if (contents.empty())
            throw RuntimeError("No contents from reading URL %s with "
                "timeout %d", url.c_str(), timeout);

        MapSP metaData(new Map(""));
        metaData->SetValue("url", url);
        metaData->SetValue("readTime", 1e3 * readTime);
        metaData->SetValue("readStart", Value(readStart));

        return object_from_data(contents, url, true, metaData, parserNoThrow);
    }
    catch (...)
    {
        url_cache_clear_entry(url);
        throw;
    }
#else
    SPI_THROW_RUNTIME_ERROR("object_from_url not supported since LIBCURL not available");
#endif
}

ObjectConstSP Service::object_coerce(
    const std::string& className,
    const Value& value,
    const InputContext* context)
{
    ObjectType* objectType = get_object_type(className);

    // ValueToObject performs simple coercion but not type checking
    ObjectConstSP obj = context->ValueToObject(value,objectType);

    // hence call ObjectType::coerce_from_object to complete the job
    return objectType->coerce_from_object(obj);
}

bool Service::is_minimal_logging() const
{
    return m_commonRuntime->is_minimal_logging();
}

bool Service::is_logging() const
{
    return m_commonRuntime->is_logging();
}

const bool* Service::is_logging_flag() const
{
    return &m_isLogging;
}

void Service::start_logging(const char* filename, const char* options, bool minimal)
{
    m_commonRuntime->start_logging(filename, options, minimal);
}

void Service::clear_logging_cache()
{
    m_commonRuntime->clear_logging_cache();
}

void Service::stop_logging()
{
    m_commonRuntime->stop_logging();
}

void Service::log_inputs(const FunctionConstSP& func)
{
    m_commonRuntime->log_inputs(func);
}

void Service::log_output(const Value& output)
{
    m_commonRuntime->log_output(output);
}

void Service::log_outputs(const MapConstSP& outputs)
{
    m_commonRuntime->log_outputs(outputs);
}

void Service::log_error(const std::exception& e)
{
    m_commonRuntime->log_error(e);
}

void Service::log_message(const std::string& msg)
{
    m_commonRuntime->log_message(msg);
}

void Service::set_last_error(const std::string& error)
{
    m_commonRuntime->set_last_error(error);
}

const std::string& Service::get_last_error() const
{
    return m_commonRuntime->get_last_error();
}

std::vector<std::string> Service::get_service_names() const
{
    return common_runtime()->get_service_names();
}

std::vector<std::string> Service::get_client_names() const
{
    return common_runtime()->get_client_names();
}

void Service::implement_read_cache(bool useReadCache)
{
    m_commonRuntime->use_read_cache = useReadCache;
}

void Service::clear_read_cache()
{
    m_commonRuntime->clear_read_cache();
}

void Service::add_client(const char * client)
{
    if (m_commonRuntime)
        m_commonRuntime->add_client(client);
}

bool Service::has_client(const char * client) const
{
    if (m_commonRuntime)
        return m_commonRuntime->has_client(client);
    return false;
}

CommonRuntimeSP Service::common_runtime() const
{
    return m_commonRuntime;
}

const std::string& Service::get_name() const
{
    return m_name;
}

const std::string& Service::get_namespace() const
{
    return m_namespace;
}

const std::string& Service::get_version() const
{
    return m_version;
}

bool Service::is_common_service() const
{
    return m_commonService;
}


SPI_END_NAMESPACE

