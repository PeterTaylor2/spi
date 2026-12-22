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

#ifndef _SPI_REPLAY_REPLAY_CLASSES_HPP_
#define _SPI_REPLAY_REPLAY_CLASSES_HPP_

/**
****************************************************************************
* Header file: spi_replay_replay_classes.hpp
****************************************************************************
*/

#include <spi/spi.hpp>
#include "spi_replay_map_classes.hpp"

namespace SPI_NAMESPACE {
    class ReplayAction;
    class ReplayFunctionAction;
    class ReplayObjectAction;
    class ReplayCodeGenerator;
    class ReplayLog;
} // end of namespace SPI_NAMESPACE

SPI_REPLAY_BEGIN_NAMESPACE

SPI_DECLARE_OBJECT_CLASS(ReplayError);
SPI_DECLARE_OBJECT_CLASS(ReplayObjectRef);
SPI_DECLARE_OBJECT_CLASS(ReplayMap);
SPI_DECLARE_OBJECT_CLASS(ReplayAction);
SPI_DECLARE_OBJECT_CLASS(ReplayFunctionAction);
SPI_DECLARE_OBJECT_CLASS(ReplayObjectAction);
SPI_DECLARE_OBJECT_CLASS(ReplayCodeGenerator);
SPI_DECLARE_OBJECT_CLASS(ReplayLog);

/**
****************************************************************************
* No description.
****************************************************************************
*/
class REPLAY_IMPORT ReplayError : public spi::Object
{
public:
    static ReplayErrorConstSP Make(
        const std::string& error);

    /** Use New when calling the constructor direct from the add-in level */
    static ReplayErrorConstSP New(
        const std::string& error);

    /* public accessor methods */
    std::string error() const;

    typedef spi::ObjectSmartPtr<ReplayError> outer_type;

    SPI_DECLARE_OBJECT_TYPE(ReplayError);

protected:

    ReplayError(
        const std::string& error);

private:

    std::string m_error;
};

/**
****************************************************************************
* No description.
****************************************************************************
*/
class REPLAY_IMPORT ReplayObjectRef : public spi::Object
{
public:
    static ReplayObjectRefConstSP Make(
        int ref);

    /** Use New when calling the constructor direct from the add-in level */
    static ReplayObjectRefConstSP New(
        int ref);

    /* public accessor methods */
    int ref() const;

    typedef spi::ObjectSmartPtr<ReplayObjectRef> outer_type;

    SPI_DECLARE_OBJECT_TYPE(ReplayObjectRef);

protected:

    ReplayObjectRef(
        int ref);

private:

    int m_ref;
};

/**
****************************************************************************
* Thin wrapper on the built-in type Map.
* The point is that Map has no methods and ReplayMap provides them instead.
****************************************************************************
*/
class REPLAY_IMPORT ReplayMap : public spi::Object
{
public:
    static ReplayMapConstSP Make(
        const spi::MapObjectSP& m);

    /** Use New when calling the constructor direct from the add-in level */
    static ReplayMapConstSP New(
        const spi::MapObjectSP& m);

    /**
    ************************************************************************
    * No description.
    *
    * @param name
    ************************************************************************
    */
    spi::Variant get(
        const std::string& name) const;

    /**
    ************************************************************************
    * No description.
    *
    * @param name
    ************************************************************************
    */
    ValueType getType(
        const std::string& name) const;

    /* public accessor methods */
    std::string className() const;
    std::vector<std::string> fieldNames() const;
    int ref() const;

    typedef spi::ObjectSmartPtr<ReplayMap> outer_type;

    SPI_DECLARE_OBJECT_TYPE(ReplayMap);

protected:

    ReplayMap(
        const spi::MapObjectSP& m);

private:

    spi::MapObjectSP m_m;

    /* private accessor methods */
    spi::MapObjectSP m() const;

public:
    /**
     * Use this function when you need the actual inner type rather than MapObject
     */
    SPI_NAMESPACE::MapConstSP map() const
    {
        return m()->get_inner();
    }

    /**
     * Use this function when you need the ReplayMap given Map rather than MapObject
     */
    static ReplayMapConstSP MakeFromMap(const SPI_NAMESPACE::MapConstSP& map)
    {
        if (map)
            return ReplayMap::Make(SPI_NAMESPACE::MapObject::Make(map));
        return ReplayMapConstSP();
    }

    /**
     * Use this function to convert a scalar value to a scalar value suitable
     * for use in Replay.
     */
    static spi::Value convert_scalar_value(const spi::Value& v)
    {
        switch (v.getType())
        {
        case spi::Value::ERROR:
            return spi::Value(ReplayError::Make(v.getError()));
        case spi::Value::OBJECT_REF:
            return spi::Value(ReplayObjectRef::Make(v.getObjectRef()));
        case spi::Value::MAP:
            return spi::Value(ReplayMap::MakeFromMap(v.getMap()));
        default:
            break;
        }
        return v;
    }
};

/**
****************************************************************************
* No description.
****************************************************************************
*/
class REPLAY_IMPORT ReplayAction : public spi::Object
{
public:

    typedef spi::ObjectSmartPtr<ReplayAction> outer_type; 

    SPI_DECLARE_OBJECT_TYPE(ReplayAction);

    typedef spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayAction const > inner_type;
    inner_type get_inner() const;
    static inner_type get_inner(const outer_type& o);

    ~ReplayAction();

    static ReplayActionConstSP Wrap(const inner_type& inner);

    typedef ReplayActionConstSP (sub_class_wrapper)(const inner_type& inner);

    static std::vector<sub_class_wrapper*> g_sub_class_wrappers;

protected:

    void set_inner(const spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayAction const >&);
    ReplayAction();

private:

    /* shared pointer to implementation */
    spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayAction const > inner_value;
};

/**
****************************************************************************
* No description.
****************************************************************************
*/
class REPLAY_IMPORT ReplayFunctionAction : public ReplayAction
{
public:
    static ReplayFunctionActionConstSP Make(
        const ReplayMapConstSP& inputs,
        const ReplayMapConstSP& output,
        const std::string& comment);

    /** Use New when calling the constructor direct from the add-in level */
    static ReplayFunctionActionConstSP New(
        const ReplayMapConstSP& inputs,
        const ReplayMapConstSP& output,
        const std::string& comment);

    /* public accessor methods */
    ReplayMapConstSP inputs() const;
    ReplayMapConstSP output() const;
    std::string comment() const;

    typedef spi::ObjectSmartPtr<ReplayFunctionAction> outer_type; 

    SPI_DECLARE_OBJECT_TYPE(ReplayFunctionAction);

    typedef spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayFunctionAction const > inner_type;
    inner_type get_inner() const;
    static inner_type get_inner(const outer_type& o);

    ~ReplayFunctionAction();

    static ReplayFunctionActionConstSP Wrap(const inner_type& inner);
    static ReplayActionConstSP BaseWrap(const ReplayAction::inner_type& inner);

protected:

    void set_inner(const spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayFunctionAction const >&);

    ReplayFunctionAction(const inner_type& inner);

private:

    static inner_type make_inner(
        const ReplayMapConstSP& inputs,
        const ReplayMapConstSP& output,
        const std::string& comment);

    /* shared pointer to implementation */
    spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayFunctionAction const > inner_value;
};

/**
****************************************************************************
* No description.
****************************************************************************
*/
class REPLAY_IMPORT ReplayObjectAction : public ReplayAction
{
public:
    static ReplayObjectActionConstSP Make(
        const ReplayMapConstSP& inputs);

    /** Use New when calling the constructor direct from the add-in level */
    static ReplayObjectActionConstSP New(
        const ReplayMapConstSP& inputs);

    /* public accessor methods */
    ReplayMapConstSP inputs() const;

    typedef spi::ObjectSmartPtr<ReplayObjectAction> outer_type; 

    SPI_DECLARE_OBJECT_TYPE(ReplayObjectAction);

    typedef spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayObjectAction const > inner_type;
    inner_type get_inner() const;
    static inner_type get_inner(const outer_type& o);

    ~ReplayObjectAction();

    static ReplayObjectActionConstSP Wrap(const inner_type& inner);
    static ReplayActionConstSP BaseWrap(const ReplayAction::inner_type& inner);

protected:

    void set_inner(const spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayObjectAction const >&);

    ReplayObjectAction(const inner_type& inner);

private:

    static inner_type make_inner(
        const ReplayMapConstSP& inputs);

    /* shared pointer to implementation */
    spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayObjectAction const > inner_value;
};

/**
****************************************************************************
* No description.
****************************************************************************
*/
class REPLAY_IMPORT ReplayCodeGenerator : public spi::Object
{
public:

    /**
    ************************************************************************
    * No description.
    *
    * @param action
    ************************************************************************
    */
    virtual void GenerateFunction(
        const ReplayFunctionActionConstSP& action) const;

    /**
    ************************************************************************
    * No description.
    *
    * @param action
    ************************************************************************
    */
    virtual void GenerateObject(
        const ReplayObjectActionConstSP& action) const;

    typedef spi::ObjectSmartPtr<ReplayCodeGenerator> outer_type; 

    SPI_DECLARE_OBJECT_TYPE(ReplayCodeGenerator);

    typedef spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayCodeGenerator > inner_type;
    inner_type get_inner() const;
    static inner_type get_inner(const outer_type& o);

    ~ReplayCodeGenerator();

    static ReplayCodeGeneratorConstSP Wrap(const inner_type& inner);

    typedef ReplayCodeGeneratorConstSP (sub_class_wrapper)(const inner_type& inner);

    static std::vector<sub_class_wrapper*> g_sub_class_wrappers;

protected:

    void set_inner(const spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayCodeGenerator >&);
    ReplayCodeGenerator();

    inner_type get_delegate() const;

private:

    /* shared pointer to implementation */
    spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayCodeGenerator > inner_value;
};

/**
****************************************************************************
* No description.
****************************************************************************
*/
class REPLAY_IMPORT ReplayLog : public spi::Object
{
public:
    static ReplayLogConstSP Make(
        const std::vector<spi::MapObjectSP>& items,
        const std::vector<std::string>& comments,
        const std::vector<std::string>& serviceNames);

    /**
    ************************************************************************
    * No description.
    *
    * @param generator
    ************************************************************************
    */
    void generateCode(
        const ReplayCodeGeneratorConstSP& generator) const;

    /**
    ************************************************************************
    * No description.
    *
    * @param infilename
    ************************************************************************
    */
    static ReplayLogConstSP Read(
        const std::string& infilename);

    /* public accessor methods */
    std::vector<spi::MapObjectSP> items() const;
    std::vector<std::string> comments() const;
    std::vector<std::string> serviceNames() const;
    std::vector<ReplayActionConstSP> actions() const;

    typedef spi::ObjectSmartPtr<ReplayLog> outer_type; 

    SPI_DECLARE_OBJECT_TYPE(ReplayLog);

    typedef spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayLog > inner_type;
    inner_type get_inner() const;
    static inner_type get_inner(const outer_type& o);

    ~ReplayLog();

    static ReplayLogConstSP Wrap(const inner_type& inner);

protected:

    void set_inner(const spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayLog >&);

    ReplayLog(const inner_type& inner);

private:

    static inner_type make_inner(
        const std::vector<spi::MapObjectSP>& items,
        const std::vector<std::string>& comments,
        const std::vector<std::string>& serviceNames);

    /* shared pointer to implementation */
    spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayLog > inner_value;
};

SPI_REPLAY_END_NAMESPACE

#endif /* _SPI_REPLAY_REPLAY_CLASSES_HPP_*/

